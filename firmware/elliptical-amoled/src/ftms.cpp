// FTMS parsing and control frames shared with the current Android App.
#include "ftms.h"

namespace ftms {
namespace {

// 字段在包里的字节数（与 FtmsData.crossTrainerFields 一致）。
// bit7 阻力占 resSize 字节，其余固定：bit0 2, bit1 2, bit2 3, bit3 4,
// bit4 2, bit5 4, bit6 4, bit8 2, bit9 2, bit10 5, bit11 1, bit12 1, bit13 2, bit14 2。
int presentFieldBytes(uint32_t flags, int resSize) {
  int total = 0;
  if ((flags & 0x000001) == 0) total += 2;  // bit0 反逻辑：==0 时速度存在
  if (flags & 0x000002) total += 2;
  if (flags & 0x000004) total += 3;
  if (flags & 0x000008) total += 4;
  if (flags & 0x000010) total += 2;
  if (flags & 0x000020) total += 4;
  if (flags & 0x000040) total += 4;
  if (flags & 0x000080) total += resSize;
  if (flags & 0x000100) total += 2;
  if (flags & 0x000200) total += 2;
  if (flags & 0x000400) total += 5;
  if (flags & 0x000800) total += 1;
  if (flags & 0x001000) total += 1;
  if (flags & 0x002000) total += 2;
  if (flags & 0x004000) total += 2;
  return total;
}

struct Reader {
  const uint8_t* p;
  size_t len;
  size_t i = 0;
  bool u16(uint16_t& v) {
    if (i + 1 >= len) return false;
    v = (uint16_t)(p[i] | (p[i + 1] << 8));
    i += 2;
    return true;
  }
  bool s16(int16_t& v) {
    uint16_t raw;
    if (!u16(raw)) return false;
    v = (int16_t)raw;
    return true;
  }
  bool u24(uint32_t& v) {
    if (i + 2 >= len) return false;
    v = (uint32_t)(p[i] | (p[i + 1] << 8) | (p[i + 2] << 16));
    i += 3;
    return true;
  }
  bool u8(uint8_t& v) {
    if (i >= len) return false;
    v = p[i++];
    return true;
  }
};

// 把阻力字段按 resSize 解成“级”（double）：1 字节是 u8/10，2 字节是 s16/10。
// 0xFF（1 字节）/ 0x00FF / 0x7FFF（2 字节）是“无数据”，返回 false 表示缺失。
bool decodeResistance(Reader& r, int resSize, double& level) {
  if (resSize == 1) {
    uint8_t raw;
    if (!r.u8(raw)) return false;
    if (raw == 0xFF) return false;
    level = raw / 10.0;
    return true;
  }
  int16_t raw;
  if (!r.s16(raw)) return false;
  if (raw == 0x7FFF || raw == 0x00FF) return false;
  level = raw / 10.0;
  return true;
}

}  // namespace

bool crossTrainerLayout(const uint8_t* data, size_t len, int& flagSize, int& resSize) {
  if (data == nullptr || len < 2) return false;
  // The current App uses two-byte resistance and selects 2/3-byte flags by packet length.
  static const int kLayouts[4][2] = {{2, 2}, {3, 2}, {2, 1}, {3, 1}};
  for (int t = 0; t < 4; t++) {
    int f = kLayouts[t][0];
    int rs = kLayouts[t][1];
    if (len < (size_t)f) continue;
    uint32_t flags = (f == 3)
        ? (uint32_t)(data[0] | (data[1] << 8) | (data[2] << 16))
        : (uint32_t)(data[0] | (data[1] << 8));
    // 长度必须刚好吻合：截断包、尾部多一个字节的包都在这里被拦住。
    if ((size_t)f + (size_t)presentFieldBytes(flags, rs) != len) continue;
    // 阻力合理性：解出来的阻力 <0 或 >=100 级不是真机器，拒绝这个布局。
    // （尾部多一个字节的规范包正好是 (3,2) 的长度，靠这条拦住。）
    if (flags & 0x000080) {
      Reader r{data, len, (size_t)f};
      // 先跳到阻力字段前面
      uint16_t u16v;
      uint32_t u24v;
      int16_t s16v;
      uint8_t u8v;
      bool ok = true;
      if ((flags & 0x000001) == 0 && !r.u16(u16v)) ok = false;
      if (ok && (flags & 0x000002) && !r.u16(u16v)) ok = false;
      if (ok && (flags & 0x000004) && !r.u24(u24v)) ok = false;
      if (ok && (flags & 0x000008) && (!r.u16(u16v) || !r.u16(u16v))) ok = false;
      if (ok && (flags & 0x000010) && !r.u16(u16v)) ok = false;
      if (ok && (flags & 0x000020) && (!r.u16(u16v) || !r.u16(u16v))) ok = false;
      if (ok && (flags & 0x000040) && (!r.s16(s16v) || !r.s16(s16v))) ok = false;
      if (!ok) continue;
      double level = -1;
      if (decodeResistance(r, rs, level)) {
        if (level < 0 || level >= 100.0) continue;
      }
      (void)u8v;
    }
    flagSize = f;
    resSize = rs;
    return true;
  }
  return false;
}

bool parseCrossTrainerData(const uint8_t* data, size_t len, long localElapsedSec, Sample& out) {
  int flagSize = 0, resSize = 0;
  if (!crossTrainerLayout(data, len, flagSize, resSize)) return false;
  uint32_t flags = (flagSize == 3)
      ? (uint32_t)(data[0] | (data[1] << 8) | (data[2] << 16))
      : (uint32_t)(data[0] | (data[1] << 8));
  Reader r{data, len, (size_t)flagSize};
  out = Sample{};
  out.elapsedSec = localElapsedSec;  // 计时只用本地计时，机器的 Elapsed Time 不采用
  out.layoutFlagBytes = flagSize;
  out.layoutResistanceBytes = resSize;

  uint16_t u16v;
  int16_t s16v;
  uint32_t u24v;
  uint8_t u8v;

  // bit0 More Data：==0 时瞬时速度存在
  if ((flags & 0x000001) == 0) {
    if (!r.u16(u16v)) return false;
    if (u16v != 0xFFFF) {
      float kmh = u16v / 100.0f;
      if (kmh >= 0 && kmh <= kMaxSpeedKmh) out.speedKmh = kmh;
    }
  }
  if (flags & 0x000002) {
    if (!r.u16(u16v)) return false;  // 平均速度，跳过
  }
  if (flags & 0x000004) {
    if (!r.u24(u24v)) return false;
    if (u24v != 0xFFFFFF) out.distanceKm = u24v / 1000.0f;
  }
  if (flags & 0x000008) {
    if (!r.u16(u16v)) return false;
    if (u16v != 0xFFFF && u16v <= kMaxRpm) out.rpm = u16v;
    if (!r.u16(u16v)) return false;  // 平均步频，跳过
  }
  if (flags & 0x000010) {
    if (!r.u16(u16v)) return false;
    if (u16v != 0xFFFF) out.strides = (int)(u16v * 0.1f + 0.5f);
  }
  if (flags & 0x000020) {
    if (!r.u16(u16v) || !r.u16(u16v)) return false;  // 海拔增益，跳过
  }
  if (flags & 0x000040) {
    if (!r.s16(s16v) || !r.s16(s16v)) return false;  // 坡度、坡角，跳过
  }
  if (flags & 0x000080) {
    double level = -1;
    // 布局已验证过长度，字节一定够；decodeResistance 返回 false 表示无数据，继续解析后续字段。
    bool hasLevel = decodeResistance(r, resSize, level);
    if (hasLevel && level >= 0 && level < 100.0) {
      out.resistanceLevel = (int)(level + 0.5);
    }
  }
  if (flags & 0x000100) {
    if (!r.s16(s16v)) return false;
    if (s16v != 0x7FFF) {
      if (s16v >= 0 && s16v <= kMaxPowerWatt) {
        out.powerWatt = s16v;
      } else {
        out.powerDropped = true;
        out.powerDroppedValue = s16v;
      }
    }
  }
  if (flags & 0x000200) {
    if (!r.s16(s16v)) return false;  // 平均功率，跳过
  }
  if (flags & 0x000400) {
    if (!r.u16(u16v)) return false;
    if (u16v != 0xFFFF) out.caloriesKcal = u16v;
    if (!r.u16(u16v) || !r.u8(u8v)) return false;  // 每小时、每分钟卡路里，跳过
  }
  if (flags & 0x000800) {
    if (!r.u8(u8v)) return false;
    out.heartRateBpm = (u8v != 0xFF && u8v >= 30 && u8v <= 250) ? u8v : 0;
  }
  if (flags & 0x001000) {
    if (!r.u8(u8v)) return false;  // MET，跳过
  }
  if (flags & 0x002000) {
    if (!r.u16(u16v)) return false;
    // 只解析、不采用：计时用本地的（见 ftms.h）。留着给 Serial 日志对照。
    out.machineElapsedSec = u16v;
  }
  if (flags & 0x004000) {
    if (!r.u16(u16v)) return false;  // 剩余时间，跳过
  }
  return true;
}

bool parseIndoorBikeData(const uint8_t* data, size_t len, long localElapsedSec, Sample& out) {
  if (data == nullptr || len < 2) return false;
  const uint16_t flags = (uint16_t)(data[0] | (data[1] << 8));
  Reader r{data, len, 2};
  out = Sample{};
  out.elapsedSec = localElapsedSec;
  out.layoutFlagBytes = 2;
  out.layoutResistanceBytes = 2;

  uint16_t u16v;
  int16_t s16v;
  uint32_t u24v;
  uint8_t u8v;

  if ((flags & 0x0001) == 0) {
    if (!r.u16(u16v)) return false;
    if (u16v != 0xFFFF) {
      float kmh = u16v / 100.0f;
      if (kmh >= 0 && kmh <= kMaxSpeedKmh) out.speedKmh = kmh;
    }
  }
  if (flags & 0x0002) {
    if (!r.u16(u16v)) return false;
  }
  if (flags & 0x0004) {
    if (!r.u16(u16v)) return false;
    if (u16v != 0xFFFF) {
      int rpm = (int)((u16v + 1) / 2);
      if (rpm <= kMaxRpm) out.rpm = rpm;
    }
  }
  if (flags & 0x0008) {
    if (!r.u16(u16v)) return false;
  }
  if (flags & 0x0010) {
    if (!r.u24(u24v)) return false;
    if (u24v != 0xFFFFFF) out.distanceKm = u24v / 1000.0f;
  }
  if (flags & 0x0020) {
    if (!r.s16(s16v)) return false;
    if (s16v != 0x7FFF && s16v >= 0 && s16v < 100) out.resistanceLevel = s16v;
  }
  if (flags & 0x0040) {
    if (!r.s16(s16v)) return false;
    if (s16v != 0x7FFF && s16v >= 0 && s16v <= kMaxPowerWatt) out.powerWatt = s16v;
  }
  if (flags & 0x0080) {
    if (!r.s16(s16v)) return false;
  }
  if (flags & 0x0100) {
    if (!r.u16(u16v)) return false;
    if (u16v != 0xFFFF) out.caloriesKcal = u16v;
    if (!r.u16(u16v) || !r.u8(u8v)) return false;
  }
  if (flags & 0x0200) {
    if (!r.u8(u8v)) return false;
    out.heartRateBpm = (u8v != 0xFF && u8v >= 30 && u8v <= 250) ? u8v : 0;
  }
  if (flags & 0x0400) {
    if (!r.u8(u8v)) return false;
  }
  if (flags & 0x0800) {
    if (!r.u16(u16v)) return false;
    out.machineElapsedSec = u16v;
  }
  if (flags & 0x1000) {
    if (!r.u16(u16v)) return false;
  }
  return true;
}

size_t encodeSetResistance(int level, uint8_t* out) {
  int clamped = level < 0 ? 0 : (level > kDefaultMaxResistance ? kDefaultMaxResistance : level);
  out[0] = kOpSetResistance;
  out[1] = (uint8_t)(clamped * 10);
  return 2;
}
size_t encodeRequestControl(uint8_t* out) { out[0] = kOpRequestControl; return 1; }
size_t encodeReset(uint8_t* out) { out[0] = kOpReset; return 1; }
size_t encodeStart(uint8_t* out) { out[0] = kOpStartOrResume; return 1; }
size_t encodeStop(uint8_t* out) { out[0] = kOpStopOrPause; out[1] = kStopParamStop; return 2; }
size_t encodePause(uint8_t* out) { out[0] = kOpStopOrPause; out[1] = kStopParamPause; return 2; }

bool parseFeature(const uint8_t* data, size_t len, bool& supportsResistance, bool& canSetResistance) {
  if (len < 8 || data == nullptr) return false;
  uint32_t features = (uint32_t)(data[0] | (data[1] << 8) | (data[2] << 16) | ((uint32_t)data[3] << 24));
  uint32_t targets = (uint32_t)(data[4] | (data[5] << 8) | (data[6] << 16) | ((uint32_t)data[7] << 24));
  supportsResistance = (features & (1u << 7)) != 0;
  canSetResistance = (targets & (1u << 2)) != 0;
  return true;
}

bool parseResistanceRange(const uint8_t* data, size_t len, int& minLevel, int& maxLevel) {
  if (len < 4 || data == nullptr) return false;
  const int rawMin = (int16_t)(data[0] | (data[1] << 8));
  const int rawMax = (int16_t)(data[2] | (data[3] << 8));
  int lo = rawMin >= 0 ? (rawMin + 5) / 10 : (rawMin - 5) / 10;
  int hi = rawMax >= 0 ? (rawMax + 5) / 10 : (rawMax - 5) / 10;
  if (hi < 2 && rawMax >= 2 && rawMax <= 100) {
    lo = rawMin;
    hi = rawMax;
  }
  if (lo < kDefaultMinResistance) lo = kDefaultMinResistance;
  if (hi > kDefaultMaxResistance) hi = kDefaultMaxResistance;
  if (hi < lo) return false;
  minLevel = lo;
  maxLevel = hi;
  return true;
}

const char* controlPointFailure(const uint8_t* data, size_t len, uint8_t& requestOp, uint8_t& resultCode) {
  if (len < 3 || data == nullptr || data[0] != kOpResponseCode) return nullptr;
  requestOp = data[1];
  resultCode = data[2];
  if (resultCode == 0x01) return nullptr;  // 成功
  switch (resultCode) {
    case 0x02: return "not supported by machine";
    case 0x03: return "invalid parameter (resistance out of range?)";
    case 0x04: return "machine failed to execute";
    case 0x05: return "control not acquired yet";
    default: return "unknown error";
  }
}

bool statusOpcode(const uint8_t* data, size_t len, uint8_t& op, int& resistanceLevel) {
  if (len < 1 || data == nullptr) return false;
  op = data[0];
  resistanceLevel = -1;
  if (op == 0x07 && len >= 3) {
    int16_t raw = (int16_t)(data[1] | (data[2] << 8));
    resistanceLevel = raw >= 0 ? (raw + 5) / 10 : -1;
  } else if (op == 0x07 && len == 2) {
    resistanceLevel = (data[1] + 5) / 10;
  }
  // 只提示有意义的状态：重置/停止/开始/阻力改变/控制权收回
  return op == 0x01 || op == 0x02 || op == 0x03 || op == 0x04 || op == 0x07 || op == 0xFF;
}

}  // namespace ftms
