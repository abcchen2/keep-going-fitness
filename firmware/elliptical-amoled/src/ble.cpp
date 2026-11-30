#include "ble.h"

#include <math.h>

namespace {
constexpr uint32_t kScanDurationMs = 12000;
constexpr uint16_t kFtmsService = 0x1826;
constexpr uint16_t kV2Service = 0x8800;
constexpr uint16_t kV1Services[] = {0xFFE0, 0xFFF0, 0xFFC0};
constexpr uint16_t kV1NotifyIds[] = {0xFFE4, 0xFFE1, 0xFFEA, 0xFFF4, 0xFFEB};
constexpr uint16_t kPreferredServices[] = {0x8800, 0x1826, 0xFFF0, 0xFFE0, 0xFFC0};
constexpr int kHuanTongWeightKg = 89;

Ble bleInstance;

struct NotifyEvent {
  uint32_t connectionId;
  uint16_t uuid;
  uint8_t length;
  uint8_t data[64];
};

struct DisconnectEvent {
  NimBLEClient* client;
  uint32_t connectionId;
};

bool uuidIs(const NimBLEUUID& uuid, uint16_t id) {
  return uuid == NimBLEUUID(id);
}

uint16_t u16be(const uint8_t* data) {
  return static_cast<uint16_t>((data[0] << 8) | data[1]);
}

uint32_t u32be(const uint8_t* data) {
  return (static_cast<uint32_t>(data[0]) << 24) | (static_cast<uint32_t>(data[1]) << 16) |
         (static_cast<uint32_t>(data[2]) << 8) | data[3];
}

bool advertisesAnyService(const NimBLEAdvertisedDevice* device) {
  if (!device->haveServiceUUID()) return false;
  for (uint16_t id : kPreferredServices) {
    if (device->isAdvertisingService(NimBLEUUID(id))) return true;
  }
  return false;
}

bool hasMbInName(const String& name) {
  String upper = name;
  upper.toUpperCase();
  return upper.indexOf("MB") >= 0;
}

bool hasPreferredName(const String& name) {
  String upper = name;
  upper.toUpperCase();
  return upper.startsWith("MOBI") || upper.startsWith("MB-") || hasMbInName(name);
}

void onNotify(BLERemoteCharacteristic* characteristic, uint8_t* data, size_t length, bool) {
  bleInstance.enqueueNotify(characteristic->getUUID(), data, length);
}

class ScanCallbacks : public NimBLEScanCallbacks {
 public:
  void onResult(const NimBLEAdvertisedDevice* device) override {
    bleInstance.addOrUpdateDevice(device);
  }

  void onScanEnd(const NimBLEScanResults&, int reason) override {
    bleInstance.handleScanEnd(reason);
  }
};

class ClientCallbacks : public NimBLEClientCallbacks {
 public:
  explicit ClientCallbacks(uint32_t connectionId) : connectionId_(connectionId) {}

  void onDisconnect(NimBLEClient* client, int reason) override {
    Serial.printf("[BLE] disconnected, reason=%d\n", reason);
    bleInstance.handleDisconnect(client, connectionId_);
  }

 private:
  uint32_t connectionId_;
};
}

Ble& ble = bleInstance;

void Ble::begin() {
  scanQueue_ = xQueueCreate(32, sizeof(BleScanEvent));
  notifyQueue_ = xQueueCreate(16, sizeof(NotifyEvent));
  disconnectQueue_ = xQueueCreate(4, sizeof(DisconnectEvent));
  if (!scanQueue_ || !notifyQueue_ || !disconnectQueue_) {
    Serial.println("[BLE] event queue allocation failed");
  }
  NimBLEDevice::init("EllipticalRound");
  NimBLEDevice::setPower(ESP_PWR_LVL_P9);
  NimBLEScan* scan = NimBLEDevice::getScan();
  scan->setScanCallbacks(new ScanCallbacks());
  scan->setActiveScan(true);
  scan->setInterval(100);
  scan->setWindow(99);
  Serial.println("[BLE] NimBLE ready");
}

void Ble::startScan() {
  if (state.scanning || state.connected || state.connecting) return;
  pendingConnectIndex_ = -1;
  NimBLEScan* scan = NimBLEDevice::getScan();
  scan->stop();
  scan->clearResults();
  scanGeneration_ = scanGeneration_ + 1;
  state.deviceCount = 0;
  state.scanFinished = false;
  state.scanning = true;
  scanEnded_ = false;
  scanIncomplete_ = false;
  state.status = "正在扫描";
  state.lastError = "";
  state.latest = ftms::Sample{};
  scanStartedMs_ = millis();
  if (!scan->start(kScanDurationMs, false)) {
    state.scanning = false;
    state.scanFinished = true;
    state.status = "蓝牙不可用";
    setError("无法启动扫描");
    return;
  }
  Serial.println("[BLE] scan started");
}

void Ble::stopScan() {
  if (!state.scanning) return;
  NimBLEDevice::getScan()->stop();
  finishScan(false);
  state.status = "扫描停止";
}

void Ble::handleScanEnd(int reason) {
  if (reason != 0) scanIncomplete_ = true;
  scanEnded_ = true;
}

void Ble::finishScan(bool allowAutoConnect) {
  state.scanning = false;
  state.scanFinished = true;
  int preferredCount = 0;
  for (int i = 0; i < state.deviceCount; ++i) {
    if (state.devices[i].preferred) {
      ++preferredCount;
    }
  }

  Serial.printf("[BLE] scan finished: %d devices, %d candidates\n", state.deviceCount, preferredCount);
  if (allowAutoConnect && state.deviceCount == 1) {
    state.status = "唯一设备，正在连接";
    connectToDevice(0);
  } else if (state.deviceCount == 0) {
    state.status = "未找到设备";
  } else if (preferredCount > 1) {
    state.status = "发现多台设备，请选择";
  } else {
    state.status = "点设备卡片连接";
  }
}

void Ble::loop() {
  if (disconnectQueue_) {
    DisconnectEvent event;
    while (xQueueReceive(disconnectQueue_, &event, 0) == pdTRUE) {
      processDisconnect(event.client, event.connectionId);
    }
  }
  const bool scanCompleted = scanEnded_;
  if (scanQueue_) {
    BleScanEvent event;
    while (xQueueReceive(scanQueue_, &event, 0) == pdTRUE) processScanEvent(event);
  }
  if (notifyQueue_) {
    NotifyEvent event;
    while (xQueueReceive(notifyQueue_, &event, 0) == pdTRUE) {
      if (event.connectionId == activeConnectionId_) handleNotify(event.uuid, event.data, event.length);
    }
  }

  const uint32_t now = millis();
  if (pendingConnectIndex_ >= 0) {
    pendingConnectIndex_ = -1;
    connectToAddress(pendingAddress_, pendingName_);
    return;
  }
  if (scanCompleted) {
    scanEnded_ = false;
    if (state.scanning && !NimBLEDevice::getScan()->isScanning()) {
      finishScan(!scanIncomplete_);
      return;
    }
  }
  if (state.scanning && now - scanStartedMs_ >= kScanDurationMs + 1000) {
    NimBLEDevice::getScan()->stop();
    finishScan(false);
    return;
  }
  if (v1DelayedFfe4_ && v1DelayedSubscribeAtMs_ && now >= v1DelayedSubscribeAtMs_) {
    subscribe(v1DelayedFfe4_);
    v1DelayedFfe4_ = nullptr;
    v1DelayedSubscribeAtMs_ = 0;
  }
  if (state.connected && state.protocol == ProtocolKind::HuanTong && now - htLastHeartbeatMs_ >= 1000) {
    htLastHeartbeatMs_ = now;
    writeHuanTongResistance();
  }
  if (ftmsPendingOpcode_ != 0xFF && now - ftmsPendingSinceMs_ >= 2500) {
    uint8_t operation = ftmsPendingOpcode_;
    ftmsPendingOpcode_ = 0xFF;
    if (operation == ftms::kOpRequestControl && ftmsRetriedAfterDenied_) operation = ftmsLastCommand_[0];
    if (operation == ftms::kOpSetResistance) {
      state.targetResistance = previousTargetResistance_;
      setError("阻力未确认");
    } else {
      workoutEvent_ = -1;
      setError("控制未确认");
    }
  }
  if (state.lastError.length() && static_cast<int32_t>(now - errorClearAtMs_) >= 0) {
    state.lastError = "";
  }
}

void Ble::addOrUpdateDevice(const NimBLEAdvertisedDevice* device) {
  if (!scanQueue_) return;
  BleScanEvent event;
  event.generation = scanGeneration_;
  event.bleAddress = device->getAddress();
  const std::string name = device->haveName() ? device->getName() : std::string();
  const std::string address = device->getAddress().toString();
  strncpy(event.name, name.c_str(), sizeof(event.name) - 1);
  strncpy(event.address, address.c_str(), sizeof(event.address) - 1);
  event.rssi = device->getRSSI();
  event.hasFtms = device->haveServiceUUID() && device->isAdvertisingService(NimBLEUUID(kFtmsService));
  event.hasAnyService = device->haveServiceUUID();
  event.hasPreferredService = advertisesAnyService(device);
  if (xQueueSend(scanQueue_, &event, 0) != pdTRUE) scanIncomplete_ = true;
}

void Ble::processScanEvent(const BleScanEvent& event) {
  if (!state.scanning || event.generation != scanGeneration_) return;
  const String name(event.name);
  const String address(event.address);
  if (name.isEmpty() && !event.hasAnyService) return;
  const bool mbPriority = hasMbInName(name);
  const bool preferred = event.hasPreferredService || hasPreferredName(name);

  int index = -1;
  for (int i = 0; i < state.deviceCount; ++i) {
    if (state.devices[i].address == address) {
      index = i;
      break;
    }
  }
  if (index < 0 && state.deviceCount >= BleState::kMaxDevices) {
    const ScannedDevice& worst = state.devices[state.deviceCount - 1];
    const bool higherPriority = (mbPriority && !worst.mbPriority) ||
                                (mbPriority == worst.mbPriority && preferred && !worst.preferred) ||
                                (mbPriority == worst.mbPriority && preferred == worst.preferred && event.rssi > worst.rssi);
    if (!higherPriority) return;
    index = state.deviceCount - 1;
  } else if (index < 0) {
    index = state.deviceCount++;
  }

  ScannedDevice& target = state.devices[index];
  target.name = name.isEmpty() ? address : name;
  target.address = address;
  target.bleAddress = event.bleAddress;
  target.rssi = event.rssi;
  target.hasFtms = event.hasFtms;
  target.mbPriority = mbPriority;
  target.preferred = preferred;

  for (int i = 0; i < state.deviceCount; ++i) {
    for (int j = i + 1; j < state.deviceCount; ++j) {
      ScannedDevice& a = state.devices[i];
      ScannedDevice& b = state.devices[j];
      const bool higherPriority = (b.mbPriority && !a.mbPriority) ||
                                  (b.mbPriority == a.mbPriority && b.preferred && !a.preferred) ||
                                  (b.mbPriority == a.mbPriority && b.preferred == a.preferred && b.rssi > a.rssi);
      if (higherPriority) {
        ScannedDevice temporary = a;
        a = b;
        b = temporary;
      }
    }
  }
}

void Ble::enqueueNotify(const NimBLEUUID& uuid, const uint8_t* data, size_t length) {
  if (!notifyQueue_ || !data || length == 0 || length > 64) return;
  static const uint16_t kKnownIds[] = {0x2A19, 0x2A37, 0x2ACE, 0x2AD9, 0x2ADA,
                                       0x880E, 0x8811, 0x8812, 0x8813, 0x88E1,
                                       0xFFE4, 0xFFE1, 0xFFEA, 0xFFF4, 0xFFEB, 0xFFF1};
  uint16_t id = 0;
  for (uint16_t candidate : kKnownIds) {
    if (uuidIs(uuid, candidate)) {
      id = candidate;
      break;
    }
  }
  if (!id) return;
  NotifyEvent event = {};
  event.connectionId = activeConnectionId_;
  event.uuid = id;
  event.length = static_cast<uint8_t>(length);
  memcpy(event.data, data, length);
  xQueueSend(notifyQueue_, &event, 0);
}

bool Ble::connectToDevice(int index) {
  if (client_ || state.connected || state.connecting || index < 0 || index >= state.deviceCount) return false;
  pendingConnectIndex_ = index;
  pendingAddress_ = state.devices[index].bleAddress;
  pendingName_ = state.devices[index].name;
  state.connecting = true;
  state.status = "正在连接";
  return true;
}

bool Ble::connectToAddress(const NimBLEAddress& address, const String& name) {
  if (state.scanning) {
    NimBLEDevice::getScan()->stop();
    state.scanning = false;
  }
  state.scanFinished = true;
  state.connecting = true;
  state.status = "正在连接";
  state.lastError = "";
  Serial.printf("[BLE] connecting to %s (%s)\n", name.c_str(), address.toString().c_str());

  client_ = NimBLEDevice::createClient();
  if (!client_) {
    state.connecting = false;
    state.status = "连接失败";
    setError("无法创建蓝牙客户端");
    return false;
  }
  activeConnectionId_ = ++nextConnectionId_;
  client_->setClientCallbacks(new ClientCallbacks(activeConnectionId_));
  client_->setConnectionParams(12, 24, 0, 200);
  if (!client_->connect(address)) {
    NimBLEClient* failed = client_;
    client_ = nullptr;
    activeConnectionId_ = 0;
    NimBLEDevice::deleteClient(failed);
    state.connecting = false;
    state.status = "连接失败";
    setError("请确认手机已断开");
    return false;
  }

  if (!clientIsConnected()) return failConnection("连接已断开");

  state.deviceName = name;
  state.connected = false;
  state.connecting = true;
  state.protocol = ProtocolKind::None;
  state.latest = ftms::Sample{};
  state.reportedResistance = -1;
  state.machineBattery = -1;
  state.minResistance = 1;
  state.maxResistance = 25;
  state.targetResistance = 8;
  state.canSetResistance = false;
  state.lastDataMs = 0;
  v1HasFrame_ = false;
  v1PendingLevel_ = -1;
  v1Type_ = 0;
  v1SubType_ = 0;
  v2Unlocked_ = false;
  v2UploadMode_ = 0;
  v2Magnets_ = 1;
  ftmsRetriedAfterDenied_ = false;
  ftmsLastCommandLength_ = 0;
  ftmsPendingOpcode_ = 0xFF;
  ftmsPendingSinceMs_ = 0;
  ftmsWorkoutStartMs_ = 0;
  workoutEvent_ = 0;

  bool hasV2 = false;
  bool hasFfe0 = false;
  bool hasFff0 = false;
  bool hasFfc0 = false;
  bool hasFtms = false;
  const auto& services = client_->getServices(true);
  for (auto* service : services) {
    const NimBLEUUID uuid = service->getUUID();
    hasV2 |= uuidIs(uuid, kV2Service);
    hasFfe0 |= uuidIs(uuid, 0xFFE0);
    hasFff0 |= uuidIs(uuid, 0xFFF0);
    hasFfc0 |= uuidIs(uuid, 0xFFC0);
    hasFtms |= uuidIs(uuid, kFtmsService);
    Serial.printf("[BLE] service %s\n", uuid.toString().c_str());
  }

  if (!clientIsConnected()) return failConnection("连接已断开");

  if (hasV2) {
    state.protocol = ProtocolKind::V2;
  } else if (hasFfe0) {
    state.protocol = ProtocolKind::V1;
  } else if (hasFff0 && name.startsWith("MOBI-") && !name.startsWith("MOBI-C")) {
    state.protocol = ProtocolKind::HuanTong;
  } else if (hasFtms) {
    state.protocol = ProtocolKind::Ftms;
  } else if (hasFff0 || hasFfc0) {
    state.protocol = ProtocolKind::V1;
  } else {
    return failConnection("不支持的协议");
  }

  bool configured = false;
  switch (state.protocol) {
    case ProtocolKind::Ftms:
      configured = configureFtms();
      break;
    case ProtocolKind::V2:
      configured = configureV2();
      break;
    case ProtocolKind::V1:
      configured = configureV1();
      break;
    case ProtocolKind::HuanTong:
      configured = configureHuanTong();
      break;
    default:
      break;
  }
  if (!configured) return false;
  if (!clientIsConnected()) return failConnection("连接已断开");
  configureStandardServices();
  if (!clientIsConnected()) return failConnection("连接已断开");

  state.connected = true;
  state.connecting = false;
  state.status = "已连接";
  Serial.printf("[BLE] connected using protocol %d\n", static_cast<int>(state.protocol));
  return true;
}

bool Ble::failConnection(const String& reason) {
  state.status = reason;
  state.connecting = false;
  state.connected = false;
  keepStatusOnDisconnect_ = true;
  setError(reason);
  if (client_) client_->disconnect();
  return false;
}

void Ble::disconnect() {
  if (!client_) return;
  if (!client_->disconnect()) {
    setError("断开失败");
    return;
  }
  state.status = "已断开";
}

bool Ble::clientIsConnected() const {
  return client_ && client_->isConnected();
}

void Ble::handleDisconnect(NimBLEClient* client, uint32_t connectionId) {
  if (!disconnectQueue_) return;
  DisconnectEvent event{client, connectionId};
  xQueueSend(disconnectQueue_, &event, 0);
}

void Ble::processDisconnect(NimBLEClient* client, uint32_t connectionId) {
  if (client != client_ || connectionId != activeConnectionId_) return;
  client_ = nullptr;
  activeConnectionId_ = 0;
  pendingConnectIndex_ = -1;
  ftmsData_ = nullptr;
  ftmsControl_ = nullptr;
  ftmsStatus_ = nullptr;
  v2Control_ = nullptr;
  v2Unlock_ = nullptr;
  v1Write_ = nullptr;
  v1DelayedFfe4_ = nullptr;
  htWrite_ = nullptr;
  state.connected = false;
  state.connecting = false;
  state.scanFinished = true;
  state.canSetResistance = false;
  state.reportedResistance = -1;
  state.protocol = ProtocolKind::None;
  v1DelayedSubscribeAtMs_ = 0;
  ftmsPendingOpcode_ = 0xFF;
  ftmsWorkoutStartMs_ = 0;
  workoutEvent_ = 0;
  if (keepStatusOnDisconnect_) {
    keepStatusOnDisconnect_ = false;
  } else if (state.status != "已断开") {
    state.status = "连接已断开";
  }
  const bool rescan = state.status == "已断开";
  NimBLEDevice::deleteClient(client);
  if (rescan) startScan();
}

BLERemoteCharacteristic* Ble::characteristic(uint16_t serviceId, uint16_t id) {
  if (!client_) return nullptr;
  BLERemoteService* service = client_->getService(NimBLEUUID(serviceId));
  return service ? service->getCharacteristic(NimBLEUUID(id)) : nullptr;
}

BLERemoteCharacteristic* Ble::characteristic(const uint16_t* services, size_t count, uint16_t id) {
  for (size_t i = 0; i < count; ++i) {
    BLERemoteCharacteristic* result = characteristic(services[i], id);
    if (result) return result;
  }
  return nullptr;
}

bool Ble::subscribe(BLERemoteCharacteristic* characteristic) {
  if (!characteristic) return false;
  if (characteristic->canNotify()) return characteristic->subscribe(true, onNotify, true);
  if (characteristic->canIndicate()) return characteristic->subscribe(false, onNotify, true);
  return false;
}

bool Ble::write(BLERemoteCharacteristic* characteristic, const uint8_t* data, size_t length) {
  if (!characteristic) return false;
  if (characteristic->canWrite()) return characteristic->writeValue(data, length, true);
  if (characteristic->canWriteNoResponse()) return characteristic->writeValue(data, length, false);
  return false;
}

void Ble::configureStandardServices() {
  BLERemoteCharacteristic* battery = characteristic(0x180F, 0x2A19);
  if (battery && battery->canRead()) {
    const std::string value = battery->readValue();
    if (!value.empty()) state.machineBattery = static_cast<uint8_t>(value[0]);
  }
  subscribe(characteristic(0x180D, 0x2A37));
}

bool Ble::configureFtms() {
  if (characteristic(kFtmsService, ftms::kTreadmillData) && !characteristic(kFtmsService, ftms::kCrossTrainerData)) {
    return failConnection("跑步机已禁用控制");
  }
  ftmsData_ = characteristic(kFtmsService, ftms::kCrossTrainerData);
  ftmsControl_ = characteristic(kFtmsService, ftms::kControlPoint);
  ftmsStatus_ = characteristic(kFtmsService, ftms::kStatus);
  if (!ftmsData_ || !subscribe(ftmsData_)) return failConnection("数据订阅失败");
  if (ftmsControl_) {
    if (ftmsControl_->canIndicate() && !ftmsControl_->subscribe(false, onNotify, true))
      return failConnection("控制订阅失败");
    const uint8_t requestControl = ftms::kOpRequestControl;
    if (!writeFtms(&requestControl, 1)) return failConnection("控制写入失败");
  }

  BLERemoteCharacteristic* feature = characteristic(kFtmsService, ftms::kFeature);
  if (feature && feature->canRead()) {
    const std::string value = feature->readValue();
    bool supports = false;
    bool canSet = false;
    if (ftms::parseFeature(reinterpret_cast<const uint8_t*>(value.data()), value.size(), supports, canSet)) {
      state.canSetResistance = ftmsControl_ && canSet;
    }
  }
  BLERemoteCharacteristic* range = characteristic(kFtmsService, ftms::kResistanceRange);
  if (range && range->canRead()) {
    const std::string value = range->readValue();
    int minimum = 1;
    int maximum = 25;
    if (ftms::parseResistanceRange(reinterpret_cast<const uint8_t*>(value.data()), value.size(), minimum, maximum)) {
      applyRange(minimum, maximum > 25 ? 25 : maximum);
    }
  }
  subscribe(ftmsStatus_);
  state.targetResistance = constrain(state.targetResistance, state.minResistance, state.maxResistance);
  previousTargetResistance_ = state.targetResistance;
  return true;
}

bool Ble::configureV2() {
  v2Control_ = characteristic(kV2Service, 0x880F);
  v2Unlock_ = characteristic(kV2Service, 0x88FF);
  state.canSetResistance = v2Control_ != nullptr;

  BLERemoteCharacteristic* upload = characteristic(kV2Service, 0x8801);
  if (upload && upload->canRead()) {
    const std::string value = upload->readValue();
    if (!value.empty()) v2UploadMode_ = static_cast<uint8_t>(value[0]);
  }

  int type = -1;
  int subType = -1;
  BLERemoteCharacteristic* sport = characteristic(kV2Service, 0x8802);
  if (sport && sport->canRead()) {
    const std::string value = sport->readValue();
    if (value.size() >= 2) {
      type = static_cast<uint8_t>(value[0]);
      subType = static_cast<uint8_t>(value[1]);
    }
  }
  if (type == 11) {
    state.maxResistance = subType == 18 ? 8 : (subType == 22 ? 40 : 24);
    state.canSetResistance = v2Control_ && (subType == 17 || subType == 19 || subType == 20 || subType == 21 || subType == 22);
  } else if (type == 10) {
    state.maxResistance = (subType == 19 || subType == 20 || subType == 22 || subType == 21) ? 32 : 24;
    state.canSetResistance = v2Control_ && (subType == 18 || subType == 23 || subType == 21);
  } else if (type >= 0) {
    state.maxResistance = 24;
    state.canSetResistance = false;
  }

  BLERemoteCharacteristic* magnets = characteristic(kV2Service, 0x8805);
  if (magnets && magnets->canRead()) {
    const std::string value = magnets->readValue();
    if (!value.empty() && value[0] != 0) v2Magnets_ = static_cast<uint8_t>(value[0]);
  }
  BLERemoteCharacteristic* range = characteristic(kV2Service, 0x8806);
  if (range && range->canRead()) {
    const std::string value = range->readValue();
    if (value.size() >= 3 && value[2] != 0) {
      applyRange(static_cast<uint8_t>(value[1]), static_cast<uint8_t>(value[2]));
      state.canSetResistance = v2Control_ && (value[0] == 4 || value[0] == 5);
    }
  }
  BLERemoteCharacteristic* gear = characteristic(kV2Service, 0x8812);
  if (gear && gear->canRead()) {
    const std::string value = gear->readValue();
    if (!value.empty()) state.reportedResistance = static_cast<uint8_t>(value[0]);
  }
  for (uint16_t id : {static_cast<uint16_t>(0x880E), static_cast<uint16_t>(0x8811),
                      static_cast<uint16_t>(0x8812), static_cast<uint16_t>(0x8813), static_cast<uint16_t>(0x88E1)}) {
    subscribe(characteristic(kV2Service, id));
  }
  state.targetResistance = constrain(state.targetResistance, state.minResistance, state.maxResistance);
  return true;
}

bool Ble::configureV1() {
  for (uint16_t service : kV1Services) {
    for (uint16_t id : kV1NotifyIds) {
      BLERemoteCharacteristic* item = characteristic(service, id);
      if (!item || !item->canNotify()) continue;
      if (id == 0xFFE4 && state.deviceName.startsWith("MB-HW")) {
        v1DelayedFfe4_ = item;
        v1DelayedSubscribeAtMs_ = millis() + 2000;
      } else {
        subscribe(item);
      }
    }
  }
  v1Write_ = characteristic(kV1Services, sizeof(kV1Services) / sizeof(kV1Services[0]), 0xFFE3);
  state.maxResistance = 24;
  state.canSetResistance = v1Write_ != nullptr;
  state.targetResistance = constrain(state.targetResistance, state.minResistance, state.maxResistance);
  return true;
}

bool Ble::configureHuanTong() {
  subscribe(characteristic(0xFFF0, 0xFFF1));
  htWrite_ = characteristic(0xFFF0, 0xFFF2);
  if (!htWrite_) return failConnection("缺少环通控制特征");
  state.maxResistance = 24;
  state.canSetResistance = true;
  state.targetResistance = constrain(state.targetResistance, 1, 24);
  state.reportedResistance = state.targetResistance;

  const int pounds = static_cast<int>(kHuanTongWeightKg * 2.2046226) & 0xFF;
  const uint8_t weight[] = {0x40, 0x00, static_cast<uint8_t>(pounds),
                            static_cast<uint8_t>(kHuanTongWeightKg),
                            static_cast<uint8_t>(0x40 + pounds + kHuanTongWeightKg)};
  if (!write(htWrite_, weight, sizeof(weight))) return failConnection("环通初始化失败");
  htLastHeartbeatMs_ = millis();
  return true;
}

void Ble::applyRange(int minimum, int maximum) {
  minimum = constrain(minimum, 1, 40);
  maximum = constrain(maximum, 1, 40);
  if (maximum < minimum) return;
  state.minResistance = minimum;
  state.maxResistance = maximum;
  state.targetResistance = constrain(state.targetResistance, minimum, maximum);
}

bool Ble::writeV2(const uint8_t* data, size_t length) {
  if (!v2Unlocked_ && v2Unlock_) {
    const uint8_t unlock[] = {0x11, 0x82, 0x07};
    if (!write(v2Unlock_, unlock, sizeof(unlock))) {
      setError("解锁失败");
      return false;
    }
    v2Unlocked_ = true;
  }
  return write(v2Control_, data, length);
}

bool Ble::writeFtms(const uint8_t* data, size_t length) {
  if (!data || length == 0 || length > sizeof(ftmsLastCommand_)) return false;
  if (ftmsControl_->canIndicate() && ftmsPendingOpcode_ != 0xFF) {
    setError("等待机器回执");
    return false;
  }
  memcpy(ftmsLastCommand_, data, length);
  ftmsLastCommandLength_ = length;
  ftmsRetriedAfterDenied_ = false;
  if (!write(ftmsControl_, data, length)) {
    setError("控制写入失败");
    return false;
  }
  if (ftmsControl_->canIndicate()) {
    ftmsPendingOpcode_ = data[0];
    ftmsPendingSinceMs_ = millis();
  }
  return true;
}

bool Ble::writeHuanTongResistance() {
  const uint8_t level = static_cast<uint8_t>(state.targetResistance);
  const uint8_t frame[] = {0x20, 0xC1, level, 0x00, static_cast<uint8_t>(0x20 + 0xC1 + level)};
  return write(htWrite_, frame, sizeof(frame));
}

bool Ble::setResistance(int level) {
  if (!state.connected) return false;
  if (!state.canSetResistance) {
    setError("机器不可远程调档");
    return false;
  }
  if (state.protocol == ProtocolKind::Ftms && ftmsPendingOpcode_ != 0xFF) {
    setError("等待机器回执");
    return false;
  }

  const int clamped = constrain(level, state.minResistance, state.maxResistance);
  previousTargetResistance_ = state.targetResistance;
  state.targetResistance = clamped;
  bool sent = false;
  switch (state.protocol) {
    case ProtocolKind::Ftms: {
      uint8_t command[2];
      const size_t length = ftms::encodeSetResistance(clamped, command);
      sent = writeFtms(command, length);
      break;
    }
    case ProtocolKind::V2: {
      const uint8_t digits = clamped >= 10 ? 2 : 1;
      const uint8_t command[] = {0x02, digits, static_cast<uint8_t>(clamped)};
      sent = writeV2(command, sizeof(command));
      break;
    }
    case ProtocolKind::V1: {
      if (!v1HasFrame_) {
        v1PendingLevel_ = clamped;
        return true;
      }
      const uint8_t command[] = {0xAB, 0x03, 0x00, v1Frame_[3], v1Frame_[4],
                                 static_cast<uint8_t>(clamped), v1Frame_[6]};
      sent = write(v1Write_, command, sizeof(command));
      break;
    }
    case ProtocolKind::HuanTong:
      sent = writeHuanTongResistance();
      if (sent) state.reportedResistance = clamped;
      break;
    default:
      break;
  }
  if (!sent) {
    state.targetResistance = previousTargetResistance_;
    setError("调档写入失败");
  } else {
    state.lastError = "";
  }
  return sent;
}

bool Ble::startWorkout() {
  if (!state.connected) return false;
  if (state.protocol == ProtocolKind::Ftms && ftmsControl_) {
    const uint8_t command = ftms::kOpStartOrResume;
    if (!writeFtms(&command, 1)) return false;
    if (!workoutCommandPending()) ftmsWorkoutStartMs_ = millis();
  } else if (state.protocol == ProtocolKind::V2 && (v2UploadMode_ & 0x02)) {
    const uint8_t command = 0x04;
    if (!writeV2(&command, 1)) return false;
  }
  return true;
}

bool Ble::pauseWorkout() {
  if (!state.connected) return false;
  if (state.protocol == ProtocolKind::Ftms && ftmsControl_) {
    const uint8_t command[] = {ftms::kOpStopOrPause, ftms::kStopParamPause};
    if (!writeFtms(command, sizeof(command))) return false;
    if (!workoutCommandPending()) ftmsWorkoutStartMs_ = 0;
  } else if (state.protocol == ProtocolKind::V2 && (v2UploadMode_ & 0x02)) {
    const uint8_t command = 0x05;
    if (!writeV2(&command, 1)) return false;
  }
  return true;
}

bool Ble::stopWorkout() {
  if (!state.connected) return false;
  if (state.protocol == ProtocolKind::Ftms && ftmsControl_) {
    const uint8_t command[] = {ftms::kOpStopOrPause, ftms::kStopParamStop};
    if (!writeFtms(command, sizeof(command))) return false;
    if (!workoutCommandPending()) ftmsWorkoutStartMs_ = 0;
  } else if (state.protocol == ProtocolKind::V2 && (v2UploadMode_ & 0x02)) {
    const uint8_t command = 0x03;
    if (!writeV2(&command, 1)) return false;
  }
  return true;
}

bool Ble::workoutCommandPending() const {
  return state.protocol == ProtocolKind::Ftms && ftmsPendingOpcode_ != 0xFF;
}

int Ble::consumeWorkoutEvent() {
  const int event = workoutEvent_;
  workoutEvent_ = 0;
  return event;
}

void Ble::setError(const String& error) {
  state.lastError = error;
  errorClearAtMs_ = millis() + 3500;
  Serial.printf("[BLE] %s\n", error.c_str());
}

void Ble::mergeSample(const ftms::Sample& sample) {
  if (sample.speedKmh >= 0) state.latest.speedKmh = sample.speedKmh;
  if (sample.rpm >= 0) state.latest.rpm = sample.rpm;
  if (sample.distanceKm >= 0) state.latest.distanceKm = sample.distanceKm;
  if (sample.caloriesKcal >= 0) state.latest.caloriesKcal = sample.caloriesKcal;
  if (sample.powerWatt >= 0) state.latest.powerWatt = sample.powerWatt;
  if (sample.heartRateBpm >= 0) state.latest.heartRateBpm = sample.heartRateBpm;
  if (sample.resistanceLevel >= 0) state.latest.resistanceLevel = sample.resistanceLevel;
  if (sample.strides >= 0) state.latest.strides = sample.strides;
  state.latest.elapsedSec = sample.elapsedSec;
  state.latest.machineElapsedSec = sample.machineElapsedSec;
  state.latest.layoutFlagBytes = sample.layoutFlagBytes;
  state.latest.layoutResistanceBytes = sample.layoutResistanceBytes;
  state.lastDataMs = millis();
}

void Ble::handleFtmsControl(const uint8_t* data, size_t length) {
  if (length < 3 || data[0] != ftms::kOpResponseCode) return;
  uint8_t operation = data[1];
  uint8_t result = data[2];
  if (ftmsPendingOpcode_ == 0xFF || operation != ftmsPendingOpcode_) return;

  if (operation == ftms::kOpRequestControl && ftmsRetriedAfterDenied_) {
    operation = ftmsLastCommand_[0];
    if (result == 1 && write(ftmsControl_, ftmsLastCommand_, ftmsLastCommandLength_)) {
      ftmsPendingOpcode_ = operation;
      ftmsPendingSinceMs_ = millis();
      return;
    }
    result = 0x04;
  } else if (operation != ftms::kOpRequestControl && result == 0x05 && !ftmsRetriedAfterDenied_) {
    ftmsRetriedAfterDenied_ = true;
    const uint8_t requestControl = ftms::kOpRequestControl;
    if (write(ftmsControl_, &requestControl, 1)) {
      ftmsPendingOpcode_ = requestControl;
      ftmsPendingSinceMs_ = millis();
      return;
    }
  }

  ftmsPendingOpcode_ = 0xFF;
  if (result == 0x01) {
    if (operation == ftms::kOpSetResistance) {
      state.lastError = "";
    } else if (operation == ftms::kOpStartOrResume) {
      ftmsWorkoutStartMs_ = millis();
      workoutEvent_ = 1;
    } else if (operation == ftms::kOpStopOrPause) {
      ftmsWorkoutStartMs_ = 0;
      workoutEvent_ = ftmsLastCommandLength_ >= 2 && ftmsLastCommand_[1] == ftms::kStopParamPause ? 2 : 3;
    }
    return;
  }

  if (operation == ftms::kOpSetResistance) {
    state.targetResistance = previousTargetResistance_;
    setError("调档被拒绝");
  } else {
    workoutEvent_ = -1;
    setError("控制指令被拒绝");
  }
}

void Ble::handleV2Notification(uint16_t id, const uint8_t* data, size_t length) {
  if (length == 0) return;
  if (id == 0x8812) {
    state.reportedResistance = data[0];
    return;
  }
  if (id == 0x8811 && (v2UploadMode_ == 1 || v2UploadMode_ == 3) && length >= 2) {
    const uint16_t interval = u16be(data);
    state.latest.rpm = interval == 0 ? 0 : static_cast<int>(60000.0f / interval / v2Magnets_ + 0.5f);
    state.lastDataMs = millis();
    return;
  }
  if (id == 0x8813 && (v2UploadMode_ == 2 || v2UploadMode_ == 3) &&
      (length == 9 || length == 11 || length == 13)) {
    state.latest.speedKmh = data[0] / 10.0f;
    state.latest.rpm = data[2];
    state.latest.distanceKm = u16be(data + 5) / 1000.0f;
    state.latest.caloriesKcal = static_cast<int>(u16be(data + 7) / 10.0f + 0.5f);
    state.lastDataMs = millis();
  }
}

void Ble::handleV1Notification(const uint8_t* data, size_t length) {
  if (length < 11 || data[0] != 0xAB) return;
  if (data[1] == 0x04 || !v1HasFrame_) {
    memcpy(v1Frame_, data, min(sizeof(v1Frame_), length));
    v1HasFrame_ = true;
  }
  if (data[2] <= 3) state.machineBattery = data[5];

  if (data[1] == 0x04) {
    v1Type_ = data[3];
    v1SubType_ = data[4];
    if (v1Type_ == 11) {
      state.maxResistance = v1SubType_ == 18 ? 8 : 24;
      state.canSetResistance = v1Write_ && (v1SubType_ == 17 || v1SubType_ == 19);
    } else if (v1Type_ == 10) {
      state.maxResistance = (v1SubType_ == 19 || v1SubType_ == 20 || v1SubType_ == 22 || v1SubType_ == 21) ? 32 : 24;
      state.canSetResistance = v1Write_ && (v1SubType_ == 18 || v1SubType_ == 23 || v1SubType_ == 21);
    } else {
      state.canSetResistance = false;
    }
    state.targetResistance = constrain(state.targetResistance, state.minResistance, state.maxResistance);
    if (length > 13 && (v1Type_ == 10 || v1Type_ == 11)) state.reportedResistance = data[13];
  }

  if (v1Type_ == 10 || v1Type_ == 11) {
    const uint32_t interval = u32be(data + 7);
    float rpm = interval ? 60000.0f / interval : 0;
    if (v1Type_ == 11 && v1SubType_ == 17) rpm /= 2;
    state.latest.rpm = static_cast<int>(rpm + 0.5f);
    state.lastDataMs = millis();
  }

  if (v1PendingLevel_ >= 0) {
    const int pending = v1PendingLevel_;
    v1PendingLevel_ = -1;
    setResistance(pending);
  }
}

void Ble::handleNotify(uint16_t uuid, const uint8_t* data, size_t length) {
  if (!data || length == 0) return;
  if (uuid == 0x2A19) {
    state.machineBattery = data[0];
    return;
  }
  if (uuid == 0x2A37 && length >= 2) {
    const bool wide = data[0] & 0x01;
    if ((wide && length >= 3) || !wide) {
      const int heartRate = wide ? (data[1] | (data[2] << 8)) : data[1];
      state.latest.heartRateBpm = heartRate >= 30 && heartRate <= 250 ? heartRate : -1;
    }
    return;
  }

  switch (state.protocol) {
    case ProtocolKind::Ftms:
      if (uuid == ftms::kCrossTrainerData) {
        const uint32_t elapsed = ftmsWorkoutStartMs_ ? (millis() - ftmsWorkoutStartMs_) / 1000 : 0;
        ftms::Sample sample;
        if (ftms::parseCrossTrainerData(data, length, elapsed, sample)) {
          mergeSample(sample);
          if (sample.resistanceLevel >= 0) state.reportedResistance = sample.resistanceLevel;
        } else {
          Serial.println("[FTMS] unrecognized Cross Trainer packet");
        }
      } else if (uuid == ftms::kControlPoint) {
        handleFtmsControl(data, length);
      } else if (uuid == ftms::kStatus) {
        if (data[0] == 0x07 && length >= 2) state.reportedResistance = data[1] / 10;
        if (data[0] == 0xFF && ftmsControl_ && ftmsPendingOpcode_ == 0xFF) {
          const uint8_t requestControl = ftms::kOpRequestControl;
          writeFtms(&requestControl, 1);
        }
      }
      break;
    case ProtocolKind::V2:
      handleV2Notification(uuid, data, length);
      break;
    case ProtocolKind::V1:
      handleV1Notification(data, length);
      break;
    case ProtocolKind::HuanTong:
      if (uuid == 0xFFF1 && length == 12 && data[1] != 0) {
        char text[8];
        snprintf(text, sizeof(text), "%X%02X", data[2], data[3]);
        char* end;
        const long rpm = strtol(text, &end, 10);
        if (*end || rpm > ftms::kMaxRpm) return;
        state.latest.rpm = rpm;
        state.lastDataMs = millis();
      }
      break;
    default:
      break;
  }
}
