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
const char *ssid = "EvanautFF";
const char *password = "firefly";

WebServer server(80);

// Define pin connections
int thermoSO = 18; int thermoCLK = 5;
int thermoCS_A = 23; int thermoCS_B = 21; int thermoCS_C = 4; int thermoCS_D = 2; 

// Create instance of MAX6675
MAX6675 thermocoupleA(thermoCLK, thermoCS_A, thermoSO);
MAX6675 thermocoupleB(thermoCLK, thermoCS_B, thermoSO);
MAX6675 thermocoupleC(thermoCLK, thermoCS_C, thermoSO);
MAX6675 thermocoupleD(thermoCLK, thermoCS_D, thermoSO);

void setup() {
  Serial.begin(115200);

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

  Serial.println("Server started");
  delay(500); // Delay to give the sensors some time to settle
}

void loop() {
  server.handleClient();
}

String getCsvData() {
  char buffer[100];
  sprintf(buffer, "%.1f, %.1f, %.1f, %.1f", thermocoupleA.readFahrenheight(), thermocoupleB.readFahrenheight(), thermocoupleC.readFahrenheight(), thermocoupleD.readFahrenheight());
  return String(buffer);
}

void handle_GetRaw() {
  server.send(200, "text/html", getCsvData());
}

void handle_GetReadable() {
  String readableString = "<!DOCTYPEhtml><htmllang=\"en\"><head><meta charset=\"UTF-8\"><meta http-equiv=\"refresh\"content=\"1\"<meta name=\"viewport\"content=\"width=device-width,initial-scale=1.0\"><title>EngineVitals</title><style>body{font-family:Arial,sans-serif;text-align:center;background-color:#f5f5f5;padding-top:50px;}.reading{margin:20px 0;}.label{font-size:2em;color:#555;}.value{font-size:4em;font-weight:bold;color:#222;}</style></head><body><div class=\"reading\"><div class=\"label\">Exhaust A</div><div class=\"value\">EXHAUSTA</div></div><div class=\"reading\"><div class=\"label\">Exhaust B</div><div class=\"value\">EXHAUSTB</div></div><div class=\"reading\"><div class=\"label\">Head1</div><div class=\"value\">HEADATEMP</div></div><div class=\"reading\"><div class=\"label\">Head2</div><div class=\"value\">HEADBTEMP</div></div></body></html>";
  readableString.replace("EXHAUSTA", String(thermocoupleA.readFahrenheight()));
  readableString.replace("EXHAUSTB", String(thermocoupleB.readFahrenheight()));
  readableString.replace("HEADATEMP", String(thermocoupleC.readFahrenheight()));
  readableString.replace("HEADBTEMP", String(thermocoupleD.readFahrenheight()));
  server.send(200, "text/html", readableString);
}

void handle_WifiNotFound() {
  server.send(404, "text/plain", "Not found");
}
