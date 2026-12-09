#pragma once

#include <Arduino.h>
#include <NimBLEDevice.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>

#include "ftms.h"
#include "signal_strength.h"

enum class ProtocolKind : uint8_t { None, Ftms, V2, V1, HuanTong };

struct ScannedDevice {
  String name;
  String address;
  NimBLEAddress bleAddress;
  int rssi = -127;
  RssiFilter rssiFilter;
  uint8_t signalLevel = 0;
  bool hasFtms = false;
  bool preferred = false;
  bool mbPriority = false;
};

struct BleScanEvent {
  uint32_t generation = 0;
  NimBLEAddress bleAddress;
  char name[64] = {};
  char address[18] = {};
  int rssi = -127;
  bool hasFtms = false;
  bool hasAnyService = false;
  bool hasPreferredService = false;
};

struct BleState {
  bool scanning = false;
  bool scanFinished = false;
  bool scanStoppedByUser = false;
  bool connecting = false;
  bool connected = false;
  bool reconnecting = false;
  String status = "未连接";
  String lastError;
  bool lastErrorIsResistance = false;
  String deviceName;
  ProtocolKind protocol = ProtocolKind::None;
  int machineType = 11;
  int subType = -1;
  int minResistance = 1;
  int maxResistance = 25;
  int targetResistance = 8;
  int reportedResistance = -1;
  bool canSetResistance = false;
  ftms::Sample latest;
  int machineBattery = -1;
  uint32_t lastDataMs = 0;
  uint32_t rpmUpdatedAtMs = 0;
  uint32_t heartRateUpdatedAtMs = 0;
  uint32_t resistanceCommandAtMs = 0;
  static constexpr int kMaxDevices = 16;
  ScannedDevice devices[kMaxDevices];
  int deviceCount = 0;
};

class Ble {
 public:
  BleState state;

  void begin();
  void startScan();
  void stopScan();
  void loop();
  bool connectToDevice(int index);
  void disconnect(bool autoRescan = false);
  void cancelConnect();
  bool setResistance(int level);
  bool startWorkout();
  bool pauseWorkout();
  bool stopWorkout();
  void showError(const String& error);

  void addOrUpdateDevice(const NimBLEAdvertisedDevice* device);
  void enqueueNotify(const NimBLEUUID& uuid, const uint8_t* data, size_t length);
  void handleDisconnect(NimBLEClient* client, uint32_t connectionId);
  void handleScanEnd(int reason);

 private:
  bool connectToAddress(const NimBLEAddress& address, const String& name);
  bool configureFtms();
  bool configureV2();
  bool configureV1();
  bool configureHuanTong();
  void configureStandardServices();
  bool failConnection(const String& reason);
  bool clientIsConnected() const;
  BLERemoteCharacteristic* characteristic(uint16_t service, uint16_t id);
  BLERemoteCharacteristic* characteristic(const uint16_t* services, size_t count, uint16_t id);
  bool subscribe(BLERemoteCharacteristic* characteristic);
  bool write(BLERemoteCharacteristic* characteristic, const uint8_t* data, size_t length);
  bool writeV2(const uint8_t* data, size_t length, bool isResistance = false);
  bool writeFtms(const uint8_t* data, size_t length);
  bool writeHuanTongResistance();
  void finishScan(bool allowAutoConnect);
  void processScanEvent(const BleScanEvent& event);
  void processDisconnect(NimBLEClient* client, uint32_t connectionId);
  void setError(const String& error, bool isResistance = false);
  void applyRange(int minimum, int maximum);
  void mergeSample(const ftms::Sample& sample);
  void handleNotify(uint16_t uuid, const uint8_t* data, size_t length);
  void checkHeartRateWatchdog(uint32_t now);
  void handleFtmsControl(const uint8_t* data, size_t length);
  void handleV2Notification(uint16_t id, const uint8_t* data, size_t length);
  void handleV1Notification(const uint8_t* data, size_t length);

  QueueHandle_t scanQueue_ = nullptr;
  QueueHandle_t notifyQueue_ = nullptr;
  QueueHandle_t disconnectQueue_ = nullptr;
  NimBLEClient* client_ = nullptr;
  uint32_t nextConnectionId_ = 0;
  volatile uint32_t activeConnectionId_ = 0;
  BLERemoteCharacteristic* ftmsData_ = nullptr;
  BLERemoteCharacteristic* ftmsBikeData_ = nullptr;
  BLERemoteCharacteristic* ftmsControl_ = nullptr;
  BLERemoteCharacteristic* ftmsStatus_ = nullptr;
  BLERemoteCharacteristic* v2Control_ = nullptr;
  BLERemoteCharacteristic* v2Unlock_ = nullptr;
  BLERemoteCharacteristic* v1Write_ = nullptr;
  BLERemoteCharacteristic* v1DelayedFfe4_ = nullptr;
  BLERemoteCharacteristic* htWrite_ = nullptr;
  BLERemoteCharacteristic* heartRate_ = nullptr;
  // Heart-rate watchdog: see Ble::loop().
  bool heartRateNotified_ = false;     // 0x2A37 delivered a valid reading on this link
  bool heartRateContact_ = false;      // last 0x2A37 reading was valid (only for the serial log)
  uint32_t heartRateValidAtMs_ = 0;    // last valid reading from any source (0x2A37 or FTMS)
  uint32_t heartRatePacketAtMs_ = 0;   // last 0x2A37 notification of any value
  uint32_t heartRateResubscribedAtMs_ = 0;
  uint32_t scanStartedMs_ = 0;
  uint32_t errorClearAtMs_ = 0;
  uint32_t v1DelayedSubscribeAtMs_ = 0;
  uint32_t htLastHeartbeatMs_ = 0;
  uint32_t ftmsWorkoutStartMs_ = 0;
  uint32_t disconnectRequestedAtMs_ = 0;
  uint32_t reconnectAtMs_ = 0;
  int reconnectAttempts_ = 0;
  bool userDisconnect_ = false;
  bool rescanOnDisconnect_ = false;
  bool restoreResistanceOnConnect_ = false;
  int savedTargetResistance_ = 8;
  NimBLEAddress lastConnectedAddress_;
  String lastConnectedName_;
  bool keepStatusOnDisconnect_ = false;
  bool v2Unlocked_ = false;
  uint8_t v2UploadMode_ = 0;
  uint8_t v2Magnets_ = 1;
  uint8_t v1Type_ = 0;
  uint8_t v1SubType_ = 0;
  uint8_t v1Frame_[14] = {};
  bool v1HasFrame_ = false;
  int v1PendingLevel_ = -1;
  uint8_t ftmsLastCommand_[3] = {};
  size_t ftmsLastCommandLength_ = 0;
  bool ftmsRetriedAfterDenied_ = false;
  int previousTargetResistance_ = 8;
  int pendingConnectIndex_ = -1;
  NimBLEAddress pendingAddress_;
  String pendingName_;
  volatile bool scanIncomplete_ = false;
  volatile bool scanEnded_ = false;
  volatile uint32_t scanGeneration_ = 0;
};

extern Ble& ble;
