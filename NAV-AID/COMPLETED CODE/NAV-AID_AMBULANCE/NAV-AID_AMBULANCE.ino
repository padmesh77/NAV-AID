#include <WiFi.h>
#include <esp_now.h>

// -------------------- PIN CONNECTIONS --------------------
#define DISTANCE_POT 34
#define SPEED_POT    35

#define EMERGENCY_BUTTON 25
#define CANCEL_BUTTON    26

// -------------------- AMBULANCE DETAILS --------------------
const int AMBULANCE_ID = 1;
const char AUTH_KEY[] = "NAVAID01";

// Junction ESP32 MAC Address
uint8_t junctionMAC[] = {0xB0, 0xCB, 0xD8, 0x0C, 0xC9, 0x24};

// -------------------- DATA PACKET --------------------
typedef struct AmbulancePacket {
  int ambulanceID;
  char authKey[10];
  bool emergency;
  float distance;
  float speed;
} AmbulancePacket;

AmbulancePacket ambulanceData;

// -------------------- VARIABLES --------------------
bool emergencyActive = false;

unsigned long lastSendTime = 0;
const unsigned long SEND_INTERVAL = 500;  // 500 ms

// -------------------- SETUP --------------------
void setup() {

  Serial.begin(115200);

  // Potentiometers
  pinMode(DISTANCE_POT, INPUT);
  pinMode(SPEED_POT, INPUT);

  // Buttons
  pinMode(EMERGENCY_BUTTON, INPUT_PULLUP);
  pinMode(CANCEL_BUTTON, INPUT_PULLUP);

  // ESP32 Wi-Fi Station Mode
  WiFi.mode(WIFI_STA);

  Serial.println();
  Serial.println("=================================");
  Serial.println("      NAV-AID AMBULANCE UNIT");
  Serial.println("=================================");

  Serial.print("Ambulance MAC Address: ");
  Serial.println(WiFi.macAddress());

  // Initialize ESP-NOW
  if (esp_now_init() != ESP_OK) {
    Serial.println("ERROR: ESP-NOW initialization failed!");
    return;
  }

  // Register Junction ESP32 as peer
  esp_now_peer_info_t peerInfo = {};

  memcpy(peerInfo.peer_addr, junctionMAC, 6);
  peerInfo.channel = 0;
  peerInfo.encrypt = false;

  if (esp_now_add_peer(&peerInfo) != ESP_OK) {
    Serial.println("ERROR: Failed to add Junction ESP32!");
    return;
  }

  Serial.println("ESP-NOW initialized successfully.");
  Serial.println("Junction registered.");
  Serial.println();
  Serial.println("Press EMERGENCY button to START.");
  Serial.println("Press CANCEL button to STOP.");
  Serial.println("=================================");
}

// -------------------- MAIN LOOP --------------------
void loop() {

  // Emergency START button
  if (digitalRead(EMERGENCY_BUTTON) == LOW) {

    if (!emergencyActive) {
      emergencyActive = true;

      Serial.println();
      Serial.println(">>> EMERGENCY ACTIVATED <<<");
    }

    delay(200);  // simple button debounce
  }

  // Cancel / STOP button
  if (digitalRead(CANCEL_BUTTON) == LOW) {

    if (emergencyActive) {
      emergencyActive = false;

      Serial.println();
      Serial.println(">>> EMERGENCY CANCELLED <<<");
    }

    delay(200);
  }

  // Send packet every 500 ms
  if (millis() - lastSendTime >= SEND_INTERVAL) {

    lastSendTime = millis();

    // Read potentiometers
    int distanceADC = analogRead(DISTANCE_POT);
    int speedADC = analogRead(SPEED_POT);

    // Convert ADC values
    float distance = (distanceADC / 4095.0) * 800.0;
    float speed = (speedADC / 4095.0) * 80.0;

    // Prepare packet
    ambulanceData.ambulanceID = AMBULANCE_ID;

    strncpy(
      ambulanceData.authKey,
      AUTH_KEY,
      sizeof(ambulanceData.authKey)
    );

    ambulanceData.authKey[sizeof(ambulanceData.authKey) - 1] = '\0';

    ambulanceData.emergency = emergencyActive;
    ambulanceData.distance = distance;
    ambulanceData.speed = speed;

    // Send packet to Junction ESP32
    esp_err_t result = esp_now_send(
      junctionMAC,
      (uint8_t *)&ambulanceData,
      sizeof(ambulanceData)
    );

    // ---------------- SERIAL MONITOR ----------------
    Serial.println("---------------------------------");

    Serial.print("Ambulance ID : ");
    Serial.println(ambulanceData.ambulanceID);

    Serial.print("Emergency    : ");

    if (emergencyActive) {
      Serial.println("ACTIVE");
    } else {
      Serial.println("INACTIVE");
    }

    Serial.print("Distance     : ");
    Serial.print(distance, 1);
    Serial.println(" m");

    Serial.print("Speed        : ");
    Serial.print(speed, 1);
    Serial.println(" km/h");

    Serial.print("Transmission : ");

    if (result == ESP_OK) {
      Serial.println("PACKET QUEUED");
    } else {
      Serial.println("SEND ERROR");
    }
  }
}