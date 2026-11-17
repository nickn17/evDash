/*
BoardInterface.cpp provides an interface for configuring and interacting with the hardware components of a device.

It allows setting a LiveData object that holds live sensor data. It allows attaching a CarInterface object that interfaces with the car's OBD port.

It provides methods for:

ShutdownDevice() - Shuts down the device by disconnecting communications, turning off peripherals, and putting the microcontroller into deep sleep mode.
It displays a countdown message, reduces the CPU speed, turns off the screen, disables wifi/BT, disconnects the comm interface, and finally puts the ESP32 into deep sleep.

SaveSettings() - Saves settings from the LiveData object into EEPROM flash memory. This persists settings across reboots.

ResetSettings() - Resets settings to factory defaults, erases EEPROM, and restarts the device.

LoadSettings() - Loads settings from EEPROM into the LiveData object on startup. It first initializes the settings struct with default values.
Then it loads the actual values from EEPROM if they exist. It handles upgrading old format settings.

attachCar() - Attaches a CarInterface object to allow communicating with the car's OBD port.

setLiveData() - Sets the LiveData object that holds the live sensor data that will be displayed and logged.

So in summary, this provides a hardware abstraction layer for interacting with the device's peripherals and configuration in a simple way.
It handles attaching communications and live data objects. And provides methods for lifecycle events like shutdown, settings load/save, factory reset, etc.
*/

#define ARDUINOJSON_USE_LONG_LONG 1

#include <WiFi.h>
#include <ArduinoJson.h>
#include <EEPROM.h>
#include "ble_compat.h"
#include "BoardInterface.h"
#include "CommObd2Ble4.h"
#include "CommObd2Can.h"
#include "LiveData.h"
#include "Solarlib.h"

/**
 * Set live data
 */
void BoardInterface::setLiveData(LiveData *pLiveData)
{
  liveData = pLiveData;
}

/**
 * Attach car interface
 */
void BoardInterface::attachCar(CarInterface *pCarInterface)
{
  carInterface = pCarInterface;
}

/**
 * Shutdown device
 */
void BoardInterface::shutdownDevice()
{
  syslog->println("Shutdown.");

  char msg[20];
  for (int i = 3; i >= 1; i--)
  {
    snprintf(msg, sizeof(msg), "Shutdown in %d sec.", i);
    displayMessage(msg, "");
    delay(1000);
  }

  setCpuFrequencyMhz(80);
  turnOffScreen();
  // WiFi.disconnect(true);
  // WiFi.mode(WIFI_OFF);

  commInterface->disconnectDevice();
  // adc_power_off();
  // esp_wifi_stop();
  esp_bt_controller_disable();

  delay(2000);
  // esp_sleep_enable_timer_wakeup(525600L * 60L * 1000000L); // minutes
  esp_deep_sleep_start();
}

/**
 * Save setting to flash memory
 */
void BoardInterface::saveSettings()
{
  syslog->println("Settings saved to eeprom.");
  EEPROM.put(0, liveData->settings);
  EEPROM.commit();
}

/**
 * Reset settings (factory reset)
 */
void BoardInterface::resetSettings()
{
  syslog->println("Factory reset.");
  liveData->settings.initFlag = 1;
  EEPROM.put(0, liveData->settings);
  EEPROM.commit();

  displayMessage("Settings erased", "Restarting in 5 secs.");

  delay(5000);
  ESP.restart();
}

/**
 * Load setting from flash memory, upgrade structure if version differs
 */
void BoardInterface::loadSettings()
{
  String tmpStr;

  // Default settings
  liveData->settings.initFlag = 183;
  liveData->settings.settingsVersion = SETTINGS_VERSION_CURRENT;
  liveData->settings.carType = CAR_KIA_ENIRO_2020_64;
  tmpStr = "00:00:00:00:00:00"; // Pair via menu (middle button)
  tmpStr.toCharArray(liveData->settings.obdMacAddress, tmpStr.length() + 1);
  tmpStr = "000018f0-0000-1000-8000-00805f9b34fb"; // Default UUID's for VGate iCar Pro BLE4 adapter
  tmpStr.toCharArray(liveData->settings.serviceUUID, tmpStr.length() + 1);
  tmpStr = "00002af0-0000-1000-8000-00805f9b34fb";
  tmpStr.toCharArray(liveData->settings.charTxUUID, tmpStr.length() + 1);
  tmpStr = "00002af1-0000-1000-8000-00805f9b34fb";
  tmpStr.toCharArray(liveData->settings.charRxUUID, tmpStr.length() + 1);
  liveData->settings.displayRotation = 1; // 1,3
  liveData->settings.distanceUnit = 'k';
  liveData->settings.temperatureUnit = 'c';
  liveData->settings.pressureUnit = 'b';
  liveData->settings.defaultScreen = 1;
  liveData->settings.lcdBrightness = 0;
  liveData->settings.predrawnChargingGraphs = 1;
  // liveData->settings.commType = COMM_TYPE_OBD2_BLE4; // BLE4
  liveData->settings.commType = COMM_TYPE_CAN_COMMU; // CAN
  liveData->settings.wifiEnabled = 0;
  tmpStr = "empty";
  tmpStr.toCharArray(liveData->settings.wifiSsid, tmpStr.length() + 1);
  tmpStr = "not_set";
  tmpStr.toCharArray(liveData->settings.wifiPassword, tmpStr.length() + 1);
  liveData->settings.ntpEnabled = 1;
  liveData->settings.ntpTimezone = 1;
  liveData->settings.ntpDaySaveTime = 0;
  liveData->settings.sdcardEnabled = 0;
  liveData->settings.sdcardAutstartLog = 1;
  tmpStr = "not_set";
  tmpStr.toCharArray(liveData->settings.gprsApn, tmpStr.length() + 1);
  // Remote upload
  tmpStr = "not_set";
  tmpStr.toCharArray(liveData->settings.remoteApiUrl, tmpStr.length() + 1);
  tmpStr = "not_set";
  tmpStr.toCharArray(liveData->settings.remoteApiKey, tmpStr.length() + 1);
  liveData->settings.headlightsReminder = 0;
  liveData->settings.gpsHwSerialPort = 255;  // off
  liveData->settings.gprsHwSerialPort = 255; // off
  liveData->settings.serialConsolePort = 0;  // hwuart0
  liveData->settings.debugLevel = 1;         // 0 - info only, 1 - debug communication (BLE/CAN), 2 - debug GSM, 3 - debug SDcard
  liveData->settings.sdcardLogIntervalSec = 2;
  liveData->settings.gprsLogIntervalSec = 60;
  liveData->settings.sleepModeLevel = SLEEP_MODE_OFF;
  liveData->settings.voltmeterEnabled = 0;
  liveData->settings.voltmeterBasedSleep = 0;
  liveData->settings.voltmeterCutOff = 12.0;
  liveData->settings.voltmeterSleep = 12.8;
  liveData->settings.voltmeterWakeUp = 13.0;
  liveData->settings.remoteUploadIntervalSec = 60;
  liveData->settings.sleepModeIntervalSec = 30;
  liveData->settings.sleepModeShutdownHrs = 72;
  liveData->settings.remoteUploadModuleType = REMOTE_UPLOAD_WIFI;
  liveData->settings.remoteUploadAbrpIntervalSec = 0;
  tmpStr = "empty";
  tmpStr.toCharArray(liveData->settings.abrpApiToken, tmpStr.length() + 1);
  // v11
  liveData->settings.timezone = 0;
  liveData->settings.daylightSaving = 0;
  liveData->settings.rightHandDrive = 0;
  // v12
  tmpStr = "empty";
  tmpStr.toCharArray(liveData->settings.wifiSsid2, tmpStr.length() + 1);
  tmpStr = "not_set";
  tmpStr.toCharArray(liveData->settings.wifiPassword2, tmpStr.length() + 1);
  liveData->settings.backupWifiEnabled = 0;
  // v13
  liveData->settings.threading = 0;
  liveData->settings.speedCorrection = 0;
  // v14
  liveData->settings.disableCommandOptimizer = 0;
  // v15
  liveData->settings.abrpSdcardLog = 0;
  // v16
  tmpStr = "OBD2"; // default BLE4 OBD2 adapter name
  tmpStr.toCharArray(liveData->settings.obd2Name, tmpStr.length() + 1);
  tmpStr = "192.168.0.10"; // legacy obd2wifi adapter ip
  tmpStr.toCharArray(liveData->settings.obd2WifiIp, tmpStr.length() + 1);
  liveData->settings.obd2WifiPort = 35000;
  // v17
  liveData->settings.settingsVersion = 17;
  liveData->settings.contributeData = 1;
  tmpStr = "\n";
  tmpStr.toCharArray(liveData->settings.contributeToken, tmpStr.length() + 1);
  liveData->settings.mqttEnabled = 0;
  tmpStr = "192.168.0.1";
  tmpStr.toCharArray(liveData->settings.mqttServer, tmpStr.length() + 1);
  tmpStr = "evdash";
  tmpStr.toCharArray(liveData->settings.mqttId, tmpStr.length() + 1);
  tmpStr = "evuser";
  tmpStr.toCharArray(liveData->settings.mqttUsername, tmpStr.length() + 1);
  tmpStr = "evpass";
  tmpStr.toCharArray(liveData->settings.mqttPassword, tmpStr.length() + 1);
  tmpStr = "evdash/sensors";
  tmpStr.toCharArray(liveData->settings.mqttPubTopic, tmpStr.length() + 1);
  // v18
  liveData->settings.settingsVersion = 18;
  liveData->settings.commandQueueAutoStop = 1;
  liveData->settings.gpsSerialPortSpeed = 9600;
  // v19
  liveData->settings.settingsVersion = 19;
  liveData->settings.boardPowerMode = 1;
  // v20
  liveData->settings.settingsVersion = 20;
  liveData->settings.gpsModuleType = GPS_MODULE_TYPE_NEO_M8N;
  // v21
  liveData->settings.settingsVersion = 21;
  liveData->settings.carSpeedType = CAR_SPEED_TYPE_AUTO;
  // v22
  liveData->settings.settingsVersion = 22;
  liveData->settings.contributeJsonType = CONTRIBUTE_JSON_TYPE_V2;
  // v23
  liveData->settings.settingsVersion = 23;
  liveData->settings.traccarEnabled = 0;
  // v24
  liveData->settings.settingsVersion = 24;
  tmpStr = "demo3.traccar.org";
  tmpStr.toCharArray(liveData->settings.traccarServerHost, tmpStr.length() + 1);
  liveData->settings.traccarServerPort = 5055;
  // v25
  liveData->settings.settingsVersion = SETTINGS_VERSION_CURRENT;
  liveData->settings.relayForMobileEnabled = 0;
  liveData->settings.relayToken[0] = '\0';
  liveData->settings.relayMobileId[0] = '\0';

  // Load settings and replace default values
  syslog->println("Reading settings from eeprom.");
  EEPROM.begin(sizeof(SETTINGS_STRUC));
  EEPROM.get(0, liveData->tmpSettings);

  // Init flash with default settings
  if (liveData->tmpSettings.initFlag != 183)
  {
    syslog->println("Settings not found. Initialization.");
    saveSettings();
  }
  else
  {
    syslog->print("Loaded settings ver.: ");
    syslog->println(liveData->tmpSettings.settingsVersion);

    // Upgrade structure
    if (liveData->settings.settingsVersion != liveData->tmpSettings.settingsVersion)
    {
      if (liveData->tmpSettings.settingsVersion == 1)
      {
        liveData->tmpSettings.settingsVersion = 2;
        liveData->tmpSettings.defaultScreen = liveData->settings.defaultScreen;
        liveData->tmpSettings.lcdBrightness = liveData->settings.lcdBrightness;
      }
      if (liveData->tmpSettings.settingsVersion == 2)
      {
        liveData->tmpSettings.settingsVersion = 3;
        liveData->tmpSettings.predrawnChargingGraphs = liveData->settings.predrawnChargingGraphs;
      }
      if (liveData->tmpSettings.settingsVersion == 3)
      {
        liveData->tmpSettings.settingsVersion = 4;
        liveData->tmpSettings.commType = COMM_TYPE_OBD2_BLE4; // BLE4
        liveData->tmpSettings.wifiEnabled = 0;
        tmpStr = "empty";
        tmpStr.toCharArray(liveData->tmpSettings.wifiSsid, tmpStr.length() + 1);
        tmpStr = "not_set";
        tmpStr.toCharArray(liveData->tmpSettings.wifiPassword, tmpStr.length() + 1);
        liveData->tmpSettings.ntpEnabled = 1;
        liveData->tmpSettings.ntpTimezone = 1;
        liveData->tmpSettings.ntpDaySaveTime = 0;
        liveData->tmpSettings.sdcardEnabled = 0;
        liveData->tmpSettings.sdcardAutstartLog = 1;
        tmpStr = "internet.t-mobile.cz";
        tmpStr.toCharArray(liveData->tmpSettings.gprsApn, tmpStr.length() + 1);
        // Remote upload
        tmpStr = "http://api.example.com";
        tmpStr.toCharArray(liveData->tmpSettings.remoteApiUrl, tmpStr.length() + 1);
        tmpStr = "example";
        tmpStr.toCharArray(liveData->tmpSettings.remoteApiKey, tmpStr.length() + 1);
        liveData->tmpSettings.headlightsReminder = 0;
      }
      if (liveData->tmpSettings.settingsVersion == 4)
      {
        liveData->tmpSettings.settingsVersion = 5;
        liveData->tmpSettings.gpsHwSerialPort = 255; // off
      }
      if (liveData->tmpSettings.settingsVersion == 5)
      {
        liveData->tmpSettings.settingsVersion = 6;
        liveData->tmpSettings.serialConsolePort = 0; // hwuart0
        liveData->tmpSettings.debugLevel = 0;        // show all
        liveData->tmpSettings.sdcardLogIntervalSec = 2;
        liveData->tmpSettings.gprsLogIntervalSec = 60;
      }
      if (liveData->tmpSettings.settingsVersion == 6)
      {
        liveData->tmpSettings.settingsVersion = 7;
        liveData->tmpSettings.sleepModeLevel = SLEEP_MODE_OFF;
      }
      if (liveData->tmpSettings.settingsVersion == 7)
      {
        liveData->tmpSettings.settingsVersion = 8;
        liveData->tmpSettings.voltmeterEnabled = 0;
        liveData->tmpSettings.voltmeterBasedSleep = 0;
        liveData->tmpSettings.voltmeterCutOff = 12.0;
        liveData->tmpSettings.voltmeterSleep = 12.8;
        liveData->tmpSettings.voltmeterWakeUp = 13.0;
      }
      if (liveData->tmpSettings.settingsVersion == 8)
      {
        liveData->tmpSettings.settingsVersion = 9;
        liveData->tmpSettings.remoteUploadIntervalSec = 60;
        liveData->tmpSettings.sleepModeIntervalSec = 30;
        liveData->tmpSettings.sleepModeShutdownHrs = 72;
        liveData->tmpSettings.remoteUploadModuleType = REMOTE_UPLOAD_WIFI;
      }
      if (liveData->tmpSettings.settingsVersion == 9)
      {
        liveData->tmpSettings.settingsVersion = 10;
        liveData->tmpSettings.remoteUploadAbrpIntervalSec = 0;
        tmpStr = "empty";
        tmpStr.toCharArray(liveData->tmpSettings.abrpApiToken, tmpStr.length() + 1);
      }
      if (liveData->tmpSettings.settingsVersion == 10)
      {
        liveData->tmpSettings.settingsVersion = 11;
        liveData->tmpSettings.timezone = 0;
        liveData->tmpSettings.daylightSaving = 0;
        liveData->tmpSettings.rightHandDrive = 0;
      }
      if (liveData->tmpSettings.settingsVersion == 11)
      {
        liveData->tmpSettings.settingsVersion = 12;
        tmpStr = "empty";
        tmpStr.toCharArray(liveData->tmpSettings.wifiSsid2, tmpStr.length() + 1);
        tmpStr = "not_set";
        tmpStr.toCharArray(liveData->tmpSettings.wifiPassword2, tmpStr.length() + 1);
        liveData->tmpSettings.backupWifiEnabled = 0;
      }
      if (liveData->tmpSettings.settingsVersion == 12)
      {
        liveData->tmpSettings.settingsVersion = 13;
        liveData->tmpSettings.threading = 0;
        liveData->tmpSettings.speedCorrection = 0;
      }
      if (liveData->tmpSettings.settingsVersion == 13)
      {
        liveData->tmpSettings.settingsVersion = 14;
        liveData->tmpSettings.disableCommandOptimizer = 0;
      }
      if (liveData->tmpSettings.settingsVersion == 14)
      {
        liveData->tmpSettings.settingsVersion = 15;
        liveData->tmpSettings.abrpSdcardLog = 0;
      }
      if (liveData->tmpSettings.settingsVersion == 15)
      {
        liveData->tmpSettings.settingsVersion = 16;
        tmpStr = "OBD2"; // default BLE4 OBD2 adapter name
        tmpStr.toCharArray(liveData->tmpSettings.obd2Name, tmpStr.length() + 1);
        tmpStr = "192.168.0.10"; // legacy obd2wifi adapter ip
        tmpStr.toCharArray(liveData->tmpSettings.obd2WifiIp, tmpStr.length() + 1);
        liveData->tmpSettings.obd2WifiPort = 35000;
      }
      if (liveData->tmpSettings.settingsVersion == 16)
      {
        liveData->tmpSettings.settingsVersion = 17;
        liveData->tmpSettings.contributeData = 1;
        tmpStr = "\n";
        tmpStr.toCharArray(liveData->tmpSettings.contributeToken, tmpStr.length() + 1);
        liveData->tmpSettings.mqttEnabled = 0;
        tmpStr = "192.168.0.1";
        tmpStr.toCharArray(liveData->tmpSettings.mqttServer, tmpStr.length() + 1);
        tmpStr = "evdash";
        tmpStr.toCharArray(liveData->tmpSettings.mqttId, tmpStr.length() + 1);
        tmpStr = "evuser";
        tmpStr.toCharArray(liveData->tmpSettings.mqttUsername, tmpStr.length() + 1);
        tmpStr = "evpass";
        tmpStr.toCharArray(liveData->tmpSettings.mqttPassword, tmpStr.length() + 1);
        tmpStr = "evdash/sensors";
        tmpStr.toCharArray(liveData->tmpSettings.mqttPubTopic, tmpStr.length() + 1);
      }
      if (liveData->tmpSettings.settingsVersion == 17)
      {
        liveData->tmpSettings.settingsVersion = 18;
        liveData->tmpSettings.commandQueueAutoStop = 1;
        liveData->tmpSettings.gpsSerialPortSpeed = 9600;
      }
      if (liveData->tmpSettings.settingsVersion == 18)
      {
        liveData->tmpSettings.settingsVersion = 19;
        liveData->tmpSettings.boardPowerMode = 1;
      }
      if (liveData->tmpSettings.settingsVersion == 19)
      {
        liveData->tmpSettings.settingsVersion = 20;
        liveData->tmpSettings.gpsModuleType = GPS_MODULE_TYPE_NEO_M8N;
      }
      if (liveData->tmpSettings.settingsVersion == 20)
      {
        liveData->tmpSettings.settingsVersion = 21;
        liveData->tmpSettings.carSpeedType = CAR_SPEED_TYPE_AUTO;
      }
      if (liveData->tmpSettings.settingsVersion == 21)
      {
        liveData->tmpSettings.settingsVersion = 22;
        liveData->tmpSettings.contributeJsonType = CONTRIBUTE_JSON_TYPE_V2;
      }
      if (liveData->tmpSettings.settingsVersion == 22)
      {
        liveData->tmpSettings.settingsVersion = 23;
        liveData->tmpSettings.traccarEnabled = 0;
      }
      if (liveData->tmpSettings.settingsVersion == 23)
      {
        liveData->tmpSettings.settingsVersion = 24;
        tmpStr = "demo3.traccar.org";
        tmpStr.toCharArray(liveData->tmpSettings.traccarServerHost, tmpStr.length() + 1);
        liveData->tmpSettings.traccarServerPort = 5055;
      }
      if (liveData->tmpSettings.settingsVersion == 24)
      {
        liveData->tmpSettings.settingsVersion = SETTINGS_VERSION_CURRENT;
        liveData->tmpSettings.relayForMobileEnabled = 0;
        liveData->tmpSettings.relayToken[0] = '\0';
        liveData->tmpSettings.relayMobileId[0] = '\0';
      }

      // Save upgraded structure
      liveData->settings = liveData->tmpSettings;
      saveSettings();
    }

    // Apply settings from flash if needed
    liveData->settings = liveData->tmpSettings;
  }

  // Defensive: force NUL termination on char[] settings fields loaded from flash,
  // so a blob corrupted by an older firmware can never be read past the array end
  // (garbage hostname/SSID DNS queries, issue #123).
#define EVDASH_TERMINATE_FIELD(f) liveData->settings.f[sizeof(liveData->settings.f) - 1] = '\0'
  EVDASH_TERMINATE_FIELD(obdMacAddress);
  EVDASH_TERMINATE_FIELD(serviceUUID);
  EVDASH_TERMINATE_FIELD(charTxUUID);
  EVDASH_TERMINATE_FIELD(charRxUUID);
  EVDASH_TERMINATE_FIELD(wifiSsid);
  EVDASH_TERMINATE_FIELD(wifiPassword);
  EVDASH_TERMINATE_FIELD(gprsApn);
  EVDASH_TERMINATE_FIELD(remoteApiUrl);
  EVDASH_TERMINATE_FIELD(remoteApiKey);
  EVDASH_TERMINATE_FIELD(abrpApiToken);
  EVDASH_TERMINATE_FIELD(wifiSsid2);
  EVDASH_TERMINATE_FIELD(wifiPassword2);
  EVDASH_TERMINATE_FIELD(obd2Name);
  EVDASH_TERMINATE_FIELD(obd2WifiIp);
  EVDASH_TERMINATE_FIELD(contributeToken);
  EVDASH_TERMINATE_FIELD(mqttServer);
  EVDASH_TERMINATE_FIELD(mqttId);
  EVDASH_TERMINATE_FIELD(mqttUsername);
  EVDASH_TERMINATE_FIELD(mqttPassword);
  EVDASH_TERMINATE_FIELD(mqttPubTopic);
  EVDASH_TERMINATE_FIELD(traccarServerHost);
  EVDASH_TERMINATE_FIELD(relayToken);
  EVDASH_TERMINATE_FIELD(relayMobileId);
#undef EVDASH_TERMINATE_FIELD

  if (liveData->settings.contributeJsonType != CONTRIBUTE_JSON_TYPE_V2)
  {
    liveData->settings.contributeJsonType = CONTRIBUTE_JSON_TYPE_V2;
    saveSettings();
  }

  if (liveData->settings.remoteUploadModuleType != REMOTE_UPLOAD_WIFI)
  {
    liveData->settings.remoteUploadModuleType = REMOTE_UPLOAD_WIFI;
    saveSettings();
  }

  if (liveData->settings.traccarEnabled > 1)
  {
    liveData->settings.traccarEnabled = 0;
    saveSettings();
  }

  if (strlen(liveData->settings.traccarServerHost) == 0)
  {
    tmpStr = "demo3.traccar.org";
    tmpStr.toCharArray(liveData->settings.traccarServerHost, tmpStr.length() + 1);
    saveSettings();
  }
  if (liveData->settings.traccarServerPort == 0)
  {
    liveData->settings.traccarServerPort = 5055;
    saveSettings();
  }

  if (liveData->settings.commType != COMM_TYPE_OBD2_BLE4 &&
      liveData->settings.commType != COMM_TYPE_CAN_COMMU)
  {
    liveData->settings.commType = COMM_TYPE_OBD2_BLE4;
    saveSettings();
  }

  syslog->setDebugLevel(liveData->settings.debugLevel);
}

/**
 * After setup
 */
void BoardInterface::afterSetup()
{
  syslog->println("BoardInterface::afterSetup");

  // Init COMM iterface
  syslog->print("Init communication device: ");
  syslog->println(liveData->settings.commType);

  if (liveData->settings.commType == COMM_TYPE_CAN_COMMU)
  {
    commInterface = new CommObd2Can();
  }
  else
  {
    commInterface = new CommObd2Ble4();
  }

  // Connect device
  commInterface->initComm(liveData, this);
  commInterface->connectDevice();
  carInterface->setCommInterface(commInterface);
}

/**
 * Custom commands
 */
void BoardInterface::customConsoleCommand(String cmd)
{
  if (cmd.equals("reboot"))
    ESP.restart();
  if (cmd.equals("saveSettings"))
    saveSettings();
  if (cmd.equals("factoryReset"))
    resetSettings();
  if (cmd.equals("time"))
    showTime();
  if (cmd.equals("ntpSync"))
    ntpSync();
  if (cmd.equals("ipconfig"))
    showNet();
  if (cmd.equals("ABRP_debug"))
    syslog->println(liveData->settings.abrpApiToken);
  if (cmd.equals("shutdown"))
    enterSleepMode(0);
  // CAN comparer
  if (cmd.equals("compare"))
    commInterface->compareCanRecords();

  int8_t idx = cmd.indexOf("=");
  if (idx == -1)
    return;

  String key = cmd.substring(0, idx);
  String value = cmd.substring(idx + 1);

  // Bounded to destination size (truncates + NUL-terminates); an over-length value
  // would otherwise overflow into adjacent settings fields (issue #123).
  if (key == "serviceUUID")
    value.toCharArray(liveData->settings.serviceUUID, sizeof(liveData->settings.serviceUUID));
  if (key == "charTxUUID")
    value.toCharArray(liveData->settings.charTxUUID, sizeof(liveData->settings.charTxUUID));
  if (key == "charRxUUID")
    value.toCharArray(liveData->settings.charRxUUID, sizeof(liveData->settings.charRxUUID));

  if (key == "wifiSsid")
    value.toCharArray(liveData->settings.wifiSsid, sizeof(liveData->settings.wifiSsid));
  if (key == "wifiPassword")
    value.toCharArray(liveData->settings.wifiPassword, sizeof(liveData->settings.wifiPassword));
  if (key == "wifiSsid2")
  {
    value.toCharArray(liveData->settings.wifiSsid2, sizeof(liveData->settings.wifiSsid2));
    if (strcmp(liveData->settings.wifiSsid2, "empty") == 0)
    {
      liveData->settings.backupWifiEnabled = 0;
    }
    else
    {
      liveData->settings.backupWifiEnabled = 1;
    }
  }
  if (key == "wifiPassword2")
    value.toCharArray(liveData->settings.wifiPassword2, sizeof(liveData->settings.wifiPassword2));
  if (key == "remoteApiUrl")
    value.toCharArray(liveData->settings.remoteApiUrl, sizeof(liveData->settings.remoteApiUrl));
  if (key == "remoteApiKey")
    value.toCharArray(liveData->settings.remoteApiKey, sizeof(liveData->settings.remoteApiKey));
  if (key == "abrpApiToken")
    value.toCharArray(liveData->settings.abrpApiToken, sizeof(liveData->settings.abrpApiToken));

  // Mqtt
  if (key == "mqttServer")
    value.toCharArray(liveData->settings.mqttServer, sizeof(liveData->settings.mqttServer));
  if (key == "mqttId")
    value.toCharArray(liveData->settings.mqttId, sizeof(liveData->settings.mqttId));
  if (key == "mqttUsername")
    value.toCharArray(liveData->settings.mqttUsername, sizeof(liveData->settings.mqttUsername));
  if (key == "mqttPassword")
    value.toCharArray(liveData->settings.mqttPassword, sizeof(liveData->settings.mqttPassword));
  if (key == "mqttPubTopic")
    value.toCharArray(liveData->settings.mqttPubTopic, sizeof(liveData->settings.mqttPubTopic));

  //
  if (key == "debugLevel")
  {
    liveData->settings.debugLevel = value.toInt();
    syslog->setDebugLevel(liveData->settings.debugLevel);
  }
  if (key == "setTime")
  {
    setTime(value);
  }
  // CAN comparer
  if (key == "record")
  {
    commInterface->recordLoop(value.toInt());
  }
  if (key == "test")
  {
    carInterface->testHandler(value);
  }
}

/**
 *  Parser response from obd2/can
 */
void BoardInterface::parseRowMerged()
{
  carInterface->parseRowMerged();
}

/**
 * Serialize parameters for abrp/remote upload/sdcard
 */
namespace
{
  void populateParamsJson(LiveData *liveData, StaticJsonDocument<4096> &jsonData, bool inclApiKey)
  {
    if (inclApiKey)
      jsonData["apiKey"] = liveData->settings.remoteApiKey;

    jsonData["carType"] = liveData->settings.carType;
    jsonData["batTotalKwh"] = liveData->params.batteryTotalAvailableKWh;
    jsonData["currTime"] = liveData->params.currentTime + (liveData->settings.timezone * 3600) + (liveData->settings.daylightSaving * 3600);
    jsonData["opTime"] = liveData->params.operationTimeSec;

    jsonData["gpsSat"] = liveData->params.gpsSat;
    jsonData["lat"] = liveData->params.gpsLat;
    jsonData["lon"] = liveData->params.gpsLon;
    jsonData["alt"] = liveData->params.gpsAlt;
    jsonData["speedKmhGPS"] = liveData->params.speedKmhGPS;
    jsonData["gpsHeading"] = liveData->params.gpsHeadingDeg;

    jsonData["ignitionOn"] = liveData->params.ignitionOn;
    jsonData["chargingOn"] = liveData->params.chargingOn;

    jsonData["socPerc"] = liveData->params.socPerc;
    jsonData["socPercBms"] = liveData->params.socPercBms;
    jsonData["sohPerc"] = liveData->params.sohPerc;
    if (liveData->params.sohAvgPerc >= 0) jsonData["sohAvgPerc"] = liveData->params.sohAvgPerc;
    if (liveData->params.moduleSohMinPerc >= 0) jsonData["moduleSohMinPerc"] = liveData->params.moduleSohMinPerc;
    jsonData["powKwh100"] = liveData->params.batPowerKwh100;
    jsonData["speedKmh"] = liveData->params.speedKmh;
    jsonData["motorRpm"] = liveData->params.motor1Rpm;
    jsonData["motor2Rpm"] = liveData->params.motor2Rpm;
    jsonData["odoKm"] = liveData->params.odoKm;

    if (liveData->params.batEnergyContent != 1)
      jsonData["batEneWh"] = liveData->params.batEnergyContent;
    if (liveData->params.batMaxEnergyContent != 1)
      jsonData["batMaxEneWh"] = liveData->params.batMaxEnergyContent;

    jsonData["batPowKw"] = liveData->params.batPowerKw;
    jsonData["batPowA"] = liveData->params.batPowerAmp;
    jsonData["batV"] = liveData->params.batVoltage;
    jsonData["cecKwh"] = liveData->params.cumulativeEnergyChargedKWh;
    jsonData["cedKwh"] = liveData->params.cumulativeEnergyDischargedKWh;
    jsonData["cccAh"] = liveData->params.cumulativeChargeCurrentAh;
    jsonData["cdcAh"] = liveData->params.cumulativeDischargeCurrentAh;
    jsonData["maxChKw"] = liveData->params.availableChargePower;
    jsonData["maxDisKw"] = liveData->params.availableDischargePower;

    jsonData["cellMinV"] = liveData->params.batCellMinV;
    jsonData["cellMaxV"] = liveData->params.batCellMaxV;
    if (liveData->params.batCellMinVNo != 255)
      jsonData["cellMinVNo"] = liveData->params.batCellMinVNo;
    if (liveData->params.batCellMaxVNo != 255)
      jsonData["cellMaxVNo"] = liveData->params.batCellMaxVNo;
    jsonData["bMinC"] = round(liveData->params.batMinC);
    jsonData["bMaxC"] = round(liveData->params.batMaxC);
    jsonData["bHeatC"] = round(liveData->params.batHeaterC);
    jsonData["bInletC"] = round(liveData->params.batInletC);
    jsonData["bFanSt"] = liveData->params.batFanStatus;
    jsonData["bWatC"] = round(liveData->params.coolingWaterTempC);
    jsonData["tmpA"] = round(liveData->params.bmsUnknownTempA);
    jsonData["tmpB"] = round(liveData->params.bmsUnknownTempB);
    jsonData["tmpC"] = round(liveData->params.bmsUnknownTempC);
    jsonData["tmpD"] = round(liveData->params.bmsUnknownTempD);

    jsonData["invC"] = round(liveData->params.inverterTempC);
    jsonData["motC"] = round(liveData->params.motorTempC);

    jsonData["auxPerc"] = liveData->params.auxPerc;
    jsonData["auxV"] = liveData->params.auxVoltage;
    jsonData["auxA"] = liveData->params.auxCurrentAmp;

    jsonData["inC"] = liveData->params.indoorTemperature;
    jsonData["outC"] = liveData->params.outdoorTemperature;
    jsonData["evapC"] = liveData->params.evaporatorTempC;
    jsonData["c1C"] = liveData->params.coolantTemp1C;
    jsonData["c2C"] = liveData->params.coolantTemp2C;

    jsonData["tFlC"] = liveData->params.tireFrontLeftTempC;
    jsonData["tFlBar"] = round(liveData->params.tireFrontLeftPressureBar * 10) / 10;
    jsonData["tFrC"] = liveData->params.tireFrontRightTempC;
    jsonData["tFrBar"] = round(liveData->params.tireFrontRightPressureBar * 10) / 10;
    jsonData["tRlC"] = liveData->params.tireRearLeftTempC;
    jsonData["tRlBar"] = round(liveData->params.tireRearLeftPressureBar * 10) / 10;
    jsonData["tRrC"] = liveData->params.tireRearRightTempC;
    jsonData["tRrBar"] = round(liveData->params.tireRearRightPressureBar * 10) / 10;
    jsonData["brakeL"] = liveData->params.brakeLights;

    jsonData["bmMode"] = liveData->getBatteryManagementModeStr(liveData->params.batteryManagementMode);

    // cell voltage
    for (int i = 0; i < liveData->params.cellCount; i++)
    {
      if (liveData->params.cellVoltage[i] == -1)
        continue;
      char key[8] = {0};
      snprintf(key, sizeof(key), "c%dV", i);
      jsonData[key] = liveData->params.cellVoltage[i];
    }
  }
} // namespace

bool BoardInterface::serializeParamsToJson(File file, bool inclApiKey)
{
  StaticJsonDocument<4096> jsonData;
  populateParamsJson(liveData, jsonData, inclApiKey);
  serializeJson(jsonData, Serial);
  serializeJson(jsonData, file);

  return true;
}

bool BoardInterface::serializeParamsToJson(String &outJson, bool inclApiKey)
{
  StaticJsonDocument<4096> jsonData;
  populateParamsJson(liveData, jsonData, inclApiKey);
  outJson = "";
  serializeJson(jsonData, outJson);
  return true;
}

/**
 * Show Network Settings
 */
void BoardInterface::showNet()
{
  String prefix = "", suffix = "";

  syslog->print("wifiSsid:  ");
  syslog->println(liveData->settings.wifiSsid);

  if (liveData->settings.backupWifiEnabled == 1)
  {
    syslog->println("Backup wifi exists");
    syslog->print("wifiSsid2: ");
    syslog->println(liveData->settings.wifiSsid2);
  }
  else
  {
    syslog->println("No wifi backup configured");
  }
  if (liveData->params.isWifiBackupLive == true)
  {
    suffix = "backup";
  }
  else
  {
    suffix = "main";
  }

  syslog->print("Active: ");
  syslog->println(suffix);
  syslog->print("IP-Address: ");
  syslog->println(WiFi.localIP().toString());
}

/**
 * Show time
 */
void BoardInterface::showTime()
{
  struct tm now;
  if (getLocalTime(&now, 0))
  {
    char dts[32];
    strftime(dts, sizeof(dts), "%Y-%m-%d %X", &now);
    syslog->print("Current time: ");
    syslog->println(dts);
  }
  else
  {
    syslog->println("Current time: not set");
  }
}

/**
 * Set time
 */
void BoardInterface::setTime(String timestamp)
{
  struct timeval tv;
  struct tm tm_tmp;
  tm_tmp.tm_year = timestamp.substring(0, 4).toInt() - 1900;
  tm_tmp.tm_mon = timestamp.substring(5, 7).toInt() - 1;
  tm_tmp.tm_mday = timestamp.substring(8, 10).toInt();
  tm_tmp.tm_hour = timestamp.substring(11, 13).toInt();
  tm_tmp.tm_min = timestamp.substring(14, 16).toInt();
  tm_tmp.tm_sec = timestamp.substring(17, 19).toInt();

  time_t t = mktime(&tm_tmp);
  tv.tv_sec = t;

  settimeofday(&tv, NULL);
  struct tm tm;
  if (getLocalTime(&tm, 0))
  {
    liveData->params.currentTime = mktime(&tm);
  }
  liveData->params.chargingStartTime = liveData->params.currentTime;

  syslog->println("New time set. Only M5 Core2 is supported.");
  showTime();
}

/**
 * Automatic brightness by sunset/sunrise
 */
void BoardInterface::calcAutomaticBrightnessLatLon()
{
  if (liveData->settings.lcdBrightness == 0) // only for automatic mode
  {
    if (liveData->params.lcdBrightnessCalc == -1 && liveData->params.gpsLat != -1.0 && liveData->params.gpsLon != -1.0)
    {
      initSolarCalc(liveData->settings.timezone, liveData->params.gpsLat, liveData->params.gpsLon);
    }
    // angle from zenith
    // <70 = 100% brightnesss
    // >100 = 15%
    double sunDeg = getSZA(liveData->params.currentTime);
    syslog->infoNolf(DEBUG_GPS, "SUN from zenith, degrees: ");
    syslog->info(DEBUG_GPS, sunDeg);
    int32_t newBrightness = (105 - sunDeg) * 3.5;
    newBrightness = (newBrightness < 15 ? 15 : (newBrightness > 100) ? 100
                                                                   : newBrightness);
    if (liveData->params.lcdBrightnessCalc != newBrightness)
    {
      liveData->params.lcdBrightnessCalc = newBrightness;
      syslog->print("New automatic brightness: ");
      syslog->println(newBrightness);
      setBrightness();
    }
  }
}
