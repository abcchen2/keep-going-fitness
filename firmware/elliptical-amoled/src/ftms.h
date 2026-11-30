#pragma once

#include <stddef.h>
#include <stdint.h>

namespace ftms {

static const uint16_t kService = 0x1826;
static const uint16_t kFeature = 0x2ACC;
static const uint16_t kTreadmillData = 0x2ACD;
static const uint16_t kCrossTrainerData = 0x2ACE;
static const uint16_t kRowerData = 0x2AD1;
static const uint16_t kIndoorBikeData = 0x2AD2;
static const uint16_t kControlPoint = 0x2AD9;
static const uint16_t kStatus = 0x2ADA;
static const uint16_t kResistanceRange = 0x2AD6;
static const uint16_t kV2Service = 0x8800;
static const uint16_t kV1ServiceFfe0 = 0xFFE0;
static const uint16_t kV1ServiceFff0 = 0xFFF0;
static const uint16_t kV1ServiceFfc0 = 0xFFC0;

static const uint8_t kOpRequestControl = 0x00;
static const uint8_t kOpReset = 0x01;
static const uint8_t kOpSetResistance = 0x04;
static const uint8_t kOpStartOrResume = 0x07;
static const uint8_t kOpStopOrPause = 0x08;
static const uint8_t kOpResponseCode = 0x80;
static const uint8_t kStopParamStop = 0x01;
static const uint8_t kStopParamPause = 0x02;

static const int kDefaultMinResistance = 1;
static const int kDefaultMaxResistance = 25;
static const int kMaxPowerWatt = 2000;
static const float kMaxSpeedKmh = 40.0f;
static const int kMaxRpm = 200;

struct Sample {
  long elapsedSec = 0;
  long machineElapsedSec = -1;
  int layoutFlagBytes = 0;
  int layoutResistanceBytes = 0;
  float speedKmh = -1;
  int rpm = -1;
  float distanceKm = -1;
  int caloriesKcal = -1;
  int powerWatt = -1;
  bool powerDropped = false;
  int powerDroppedValue = 0;
  int heartRateBpm = -1;
  int resistanceLevel = -1;
  int strides = -1;
};

// The current App prefers two-byte resistance and selects 2/3-byte flags by exact packet length.
bool crossTrainerLayout(const uint8_t* data, size_t len, int& flagSize, int& resSize);
bool parseCrossTrainerData(const uint8_t* data, size_t len, long localElapsedSec, Sample& out);
bool parseIndoorBikeData(const uint8_t* data, size_t len, long localElapsedSec, Sample& out);

size_t encodeSetResistance(int level, uint8_t* out);
size_t encodeRequestControl(uint8_t* out);
size_t encodeReset(uint8_t* out);
size_t encodeStart(uint8_t* out);
size_t encodeStop(uint8_t* out);
size_t encodePause(uint8_t* out);

bool parseFeature(const uint8_t* data, size_t len, bool& supportsResistance, bool& canSetResistance);

// 0x2AD6 starts with signed 16-bit little-endian minimum and maximum in 0.1-level units.
bool parseResistanceRange(const uint8_t* data, size_t len, int& minLevel, int& maxLevel);

const char* controlPointFailure(const uint8_t* data, size_t len, uint8_t& requestOp, uint8_t& resultCode);
bool statusOpcode(const uint8_t* data, size_t len, uint8_t& op, int& resistanceLevel);

}  // namespace ftms
