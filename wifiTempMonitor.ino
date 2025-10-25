/*
  WiFiAccessPoint.ino creates a WiFi access point and provides a web server on it.

  Steps:
  1. http://192.168.4.1/temperature to get temperatures
  1. http://192.168.4.1 to get temperatures in raw format

  */

#include <WiFi.h>
#include <WiFiAP.h>
#include "max6675.h"
#include <math.h>
#include <WebServer.h>
#include <NimBLEDevice.h>
#include <ESP32AnalogRead.h>

// Set these to your desired credentials.
const char *ssid = "combee";
const char *password = "blackandyellow";
const char *bleName = "COMBLE";
static NimBLEServer* bleServer;

WebServer server(80);

NimBLECharacteristic* oilTempCharacteristic;
NimBLECharacteristic* oilPressureCharacteristic;
NimBLECharacteristic* head1Characteristic;
NimBLECharacteristic* head2Characteristic;

bool bleDeviceConnected = false;

// Define pin connections
int oilTempPin = 1;
int oilPressurePin = 3;
int thermoSO = 21; int thermoCS_A = 38; int thermoCS_B = 7; int thermoCLK = 47;
// Define physical characteristics
float vIn = 3.3;
float oilTempResistor = 99.3;
float oilPressureResistor = 99.4;
unsigned long bleUpdateInterval = 2000;

unsigned long lastBleUpdate = 0;

ESP32AnalogRead pressureAdc;
ESP32AnalogRead temperatureAdc;

// Create instance of MAX6675
MAX6675 thermocoupleA(thermoCLK, thermoCS_A, thermoSO);
MAX6675 thermocoupleB(thermoCLK, thermoCS_B, thermoSO);

class ServerCallbacks : public NimBLEServerCallbacks {
    void onConnect(NimBLEServer* pServer, NimBLEConnInfo& connInfo) override {
        bleDeviceConnected = true;
    }

    void onDisconnect(NimBLEServer* pServer, NimBLEConnInfo& connInfo, int reason) override {
        Serial.printf("Client disconnected - start advertising\n");
        bleDeviceConnected = false;
        NimBLEDevice::startAdvertising();
    }
} bleCallbacks; 

void setup() {
  temperatureAdc.attach(oilTempPin);
  pressureAdc.attach(oilPressurePin);
  Serial.begin(115200);
  Serial.println("Starting bluetooth");

  // WIFI Setup
  if (!WiFi.softAP(ssid, password)) {
    log_e("Soft AP creation failed.");
    while(1);
  }
  server.on("/", handle_GetRaw);
  server.on("/csv", handle_GetRaw);
  server.on("/temperature", handle_GetReadable);
  server.onNotFound(handle_WifiNotFound);
  server.begin();

   // Init BLE
  NimBLEDevice::init(bleName);
  bleServer = NimBLEDevice::createServer();
  bleServer->setCallbacks(&bleCallbacks);
  NimBLEService*        engineService = bleServer->createService("EEEE");
  oilTempCharacteristic =
      engineService->createCharacteristic("000A", NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::NOTIFY);
  oilPressureCharacteristic =
      engineService->createCharacteristic("000B", NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::NOTIFY);
  head1Characteristic =
      engineService->createCharacteristic("000C", NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::NOTIFY);
  head2Characteristic =
        engineService->createCharacteristic("000D", NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::NOTIFY);
  engineService->start();

  NimBLEAdvertising *pAdvertising = NimBLEDevice::getAdvertising(); // create advertising instance
  pAdvertising->addServiceUUID(engineService->getUUID()); // advertise the UUID of our service
  pAdvertising->setName(bleName); // advertise the device name
  pAdvertising->enableScanResponse(true);
  pAdvertising->start(); // start advertising

  Serial.println("Server started");
  delay(1000); // Delay to give the sensors some time to settle
}

void loop() {
  unsigned long currentMs = millis();
  if (bleDeviceConnected && (currentMs - lastBleUpdate > bleUpdateInterval)) {
    oilTempCharacteristic->setValue(findOilTemperatureC());
    oilTempCharacteristic->notify();
    oilPressureCharacteristic->setValue(findOilPressure());
    oilPressureCharacteristic->notify();
    head1Characteristic->setValue(thermocoupleA.readCelsius());
    head1Characteristic->notify();
    head2Characteristic->setValue(thermocoupleB.readCelsius());
    head2Characteristic->notify();
  }
  server.handleClient();
}

String getCsvData() {
  char buffer[100];
  sprintf(buffer, "%d, %d, %.1f, %.1f", findOilTemperatureC(), findOilPressure(), thermocoupleA.readCelsius(), thermocoupleB.readCelsius());
  return String(buffer);
}

void handle_GetRaw() {
  server.send(200, "text/html", getCsvData());
}

void handle_GetReadable() {
  String readableString = "<!DOCTYPEhtml><htmllang=\"en\"><head><meta charset=\"UTF-8\"><meta http-equiv=\"refresh\"content=\"1\"<meta name=\"viewport\"content=\"width=device-width,initial-scale=1.0\"><title>EngineVitals</title><style>body{font-family:Arial,sans-serif;text-align:center;background-color:#f5f5f5;padding-top:50px;}.reading{margin:20px 0;}.label{font-size:2em;color:#555;}.value{font-size:4em;font-weight:bold;color:#222;}</style></head><body><div class=\"reading\"><div class=\"label\">Oil Temp</div><div class=\"value\">OILTEMP</div></div><div class=\"reading\"><div class=\"label\">Oil Pressure</div><div class=\"value\">OILPRESSURE</div></div><div class=\"reading\"><div class=\"label\">Head1</div><div class=\"value\">HEADATEMP</div></div><div class=\"reading\"><div class=\"label\">Head2</div><div class=\"value\">HEADBTEMP</div></div></body></html>";
  readableString.replace("OILTEMP", String(findOilTemperatureC()));
  readableString.replace("OILPRESSURE", String(findOilPressure()));
  readableString.replace("HEADATEMP", String(thermocoupleA.readCelsius()));
  readableString.replace("HEADBTEMP", String(thermocoupleB.readCelsius()));
  server.send(200, "text/html", readableString);
}

void handle_WifiNotFound() {
  server.send(404, "text/plain", "Not found");
}



float findVoltage(int pin) {
  int raw = analogRead(pin);
  float voltage = raw * (3.1 / 4095.0);
  return voltage;
}

float findResistance(int pin) {
  float voltage;
  if (pin == oilTempPin) {
    voltage = temperatureAdc.readVoltage();
  } else {
    voltage = pressureAdc.readVoltage();
  }
  float resistance = oilVoltageToResistance(voltage, pin);
  return resistance;
}

int findOilTemperatureC() {
  return oilResistanceToTemperatureC(findResistance(oilTempPin));
}

int findOilPressure() {
  return oilResistanceToPressure(findResistance(oilPressurePin));
}

float oilVoltageToResistance(float voltage, int pin) {
  int resistor = 100;
  if (pin == oilTempPin) {
    resistor = oilTempResistor;
  } else if (pin == oilPressurePin) {
    resistor = oilPressureResistor;
  }

  return (voltage * resistor) / (vIn - voltage);
}

// Returns the oil temp in celcius
int oilResistanceToTemperatureC(float resistance) {
  int celcius = 235 - (31 * log(resistance));
  return celcius;
} 

// Returns the pressure in PSI
int oilResistanceToPressure(float resistance) {
  int pressure = 0.42 * resistance - 5.15;
  return pressure;
}
