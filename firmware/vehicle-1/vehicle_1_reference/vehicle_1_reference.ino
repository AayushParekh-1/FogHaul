#include <WiFi.h>
#include <esp_now.h>
#include <Wire.h>
#include <Adafruit_MPU6050.h>
#include <Adafruit_Sensor.h>

// ======================================================
// VEHICLE 1
// RECEIVER + TRANSMITTER
// ======================================================

#define NODE_ID 0

// ======================================================
// PIN DEFINITIONS
// ======================================================

#define POT_PIN 34

#define TRIG_PIN 5
#define ECHO_PIN 18

#define IR_PIN 35

// MPU6050
#define SDA_PIN 21
#define SCL_PIN 22

// ======================================================
// MAC ADDRESSES
// ======================================================

// REPLACE THESE WITH ACTUAL MAC ADDRESSES

// Worker ESP32 MAC
uint8_t workerMAC[] = {
  0xXX, 0xXX, 0xXX,
  0xXX, 0xXX, 0xXX
};

// Vehicle 2 ESP32 MAC
uint8_t vehicle2MAC[] = {
  0xXX, 0xXX, 0xXX,
  0xXX, 0xXX, 0xXX
};

// ======================================================
// MESSAGE TYPES
// ======================================================

#define MSG_WORKER  1
#define MSG_ACK     2
#define MSG_VEHICLE 3

// ======================================================
// FOG LEVELS
// ======================================================

#define FOG_SAFE    0
#define FOG_MEDIUM  1
#define FOG_SEVERE  2

// ======================================================
// WORKER MESSAGE
// ======================================================

typedef struct {

  uint8_t messageType;
  uint8_t senderID;

} WorkerMessage;

// ======================================================
// ACK MESSAGE
// ======================================================

typedef struct {

  uint8_t messageType;
  uint8_t senderID;

} AckMessage;

// ======================================================
// VEHICLE DATA
// ======================================================

typedef struct {

  uint8_t messageType;
  uint8_t senderID;

  float obstacleDistance;

  float accelX;
  float accelY;
  float accelZ;

  float gyroX;
  float gyroY;
  float gyroZ;

  int potentiometerValue;

  int fogSensorValue;

  uint8_t fogLevel;

  float safeSpeed;

  bool obstacleDetected;

  bool fogAlert;

} VehicleData;

// ======================================================
// MPU6050
// ======================================================

Adafruit_MPU6050 mpu;

// ======================================================
// TIMING
// ======================================================

unsigned long lastSendTime = 0;

const unsigned long SEND_INTERVAL = 500;

// ======================================================
// SEND CALLBACK
// ESP32 CORE 3.x
// ======================================================

void onDataSent(
  const wifi_tx_info_t *info,
  esp_now_send_status_t status
) {

  if (status == ESP_NOW_SEND_SUCCESS) {

    Serial.println("Vehicle 1 → Vehicle 2 : SUCCESS");

  } else {

    Serial.println("Vehicle 1 → Vehicle 2 : FAILED");
  }
}

// ======================================================
// RECEIVE CALLBACK
// ESP32 CORE 3.x
// ======================================================

void onDataRecv(
  const esp_now_recv_info_t *info,
  const uint8_t *incomingData,
  int len
) {

  // Check minimum length
  if (len < 2) {
    return;
  }

  uint8_t messageType = incomingData[0];

  // ====================================================
  // WORKER MESSAGE
  // ====================================================

  if (messageType == MSG_WORKER) {

    if (len != sizeof(WorkerMessage)) {
      return;
    }

    WorkerMessage workerMessage;

    memcpy(
      &workerMessage,
      incomingData,
      sizeof(workerMessage)
    );

    if (workerMessage.senderID == 2) {

      Serial.println();
      Serial.println("================================");
      Serial.println("WORKER DETECTED");
      Serial.println("================================");

      // -----------------------------------------------
      // SEND ACK TO WORKER
      // -----------------------------------------------

      AckMessage ack;

      ack.messageType = MSG_ACK;
      ack.senderID = NODE_ID;

      esp_err_t result = esp_now_send(
        workerMAC,
        (uint8_t *)&ack,
        sizeof(ack)
      );

      if (result == ESP_OK) {

        Serial.println("ACK sent to Worker");

      } else {

        Serial.println("ACK failed");
      }
    }
  }
}

// ======================================================
// ADD PEER
// ======================================================

bool addPeer(uint8_t *macAddress) {

  if (esp_now_is_peer_exist(macAddress)) {
    return true;
  }

  esp_now_peer_info_t peerInfo = {};

  memcpy(
    peerInfo.peer_addr,
    macAddress,
    6
  );

  peerInfo.channel = 0;
  peerInfo.encrypt = false;

  esp_err_t result = esp_now_add_peer(&peerInfo);

  if (result == ESP_OK) {

    return true;

  } else {

    Serial.print("Peer add failed: ");
    Serial.println(result);

    return false;
  }
}

// ======================================================
// ULTRASONIC
// ======================================================

float readDistance() {

  digitalWrite(TRIG_PIN, LOW);
  delayMicroseconds(2);

  digitalWrite(TRIG_PIN, HIGH);
  delayMicroseconds(10);

  digitalWrite(TRIG_PIN, LOW);

  long duration = pulseIn(
    ECHO_PIN,
    HIGH,
    30000
  );

  if (duration == 0) {
    return -1;
  }

  float distance =
    duration * 0.0343 / 2.0;

  return distance;
}

// ======================================================
// FOG CLASSIFICATION
// ======================================================

uint8_t classifyFog(
  int sensorValue,
  float &safeSpeed,
  bool &fogAlert
) {

  // --------------------------------------------------
  // PROTOTYPE THRESHOLDS
  // MUST BE CALIBRATED WITH YOUR SENSOR
  // --------------------------------------------------

  if (sensorValue < 1200) {

    safeSpeed = 10.0;
    fogAlert = true;

    return FOG_SEVERE;

  }

  else if (sensorValue < 2500) {

    safeSpeed = 25.0;
    fogAlert = true;

    return FOG_MEDIUM;

  }

  else {

    safeSpeed = 40.0;
    fogAlert = false;

    return FOG_SAFE;
  }
}

// ======================================================
// SETUP
// ======================================================

void setup() {

  Serial.begin(115200);

  Serial.println();
  Serial.println("=================================");
  Serial.println("VEHICLE 1");
  Serial.println("RX + TX");
  Serial.println("=================================");

  // --------------------------------------------------
  // SENSOR PINS
  // --------------------------------------------------

  pinMode(POT_PIN, INPUT);

  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);

  pinMode(IR_PIN, INPUT);

  // --------------------------------------------------
  // MPU6050
  // --------------------------------------------------

  Wire.begin(
    SDA_PIN,
    SCL_PIN
  );

  if (!mpu.begin()) {

    Serial.println("MPU6050 NOT FOUND");

    while (true) {
      delay(1000);
    }
  }

  Serial.println("MPU6050 OK");

  // --------------------------------------------------
  // WIFI
  // --------------------------------------------------

  WiFi.mode(WIFI_STA);

  Serial.print("Vehicle 1 MAC: ");
  Serial.println(WiFi.macAddress());

  // --------------------------------------------------
  // ESP-NOW
  // --------------------------------------------------

  if (esp_now_init() != ESP_OK) {

    Serial.println("ESP-NOW initialization failed");

    while (true) {
      delay(1000);
    }
  }

  // --------------------------------------------------
  // CALLBACKS
  // --------------------------------------------------

  esp_now_register_send_cb(onDataSent);
  esp_now_register_recv_cb(onDataRecv);

  // --------------------------------------------------
  // ADD WORKER
  // --------------------------------------------------

  if (addPeer(workerMAC)) {

    Serial.println("Worker peer added");
  }

  // --------------------------------------------------
  // ADD VEHICLE 2
  // --------------------------------------------------

  if (addPeer(vehicle2MAC)) {

    Serial.println("Vehicle 2 peer added");
  }

  Serial.println();
  Serial.println("Vehicle 1 ready.");
}

// ======================================================
// LOOP
// ======================================================

void loop() {

  // Send sensor information every 500 ms

  if (millis() - lastSendTime >= SEND_INTERVAL) {

    lastSendTime = millis();

    // =================================================
    // READ MPU6050
    // =================================================

    sensors_event_t accel;
    sensors_event_t gyro;
    sensors_event_t temp;

    mpu.getEvent(
      &accel,
      &gyro,
      &temp
    );

    // =================================================
    // READ POTENTIOMETER
    // =================================================

    int potValue =
      analogRead(POT_PIN);

    // =================================================
    // READ ULTRASONIC
    // =================================================

    float distance =
      readDistance();

    bool obstacleDetected = false;

    if (
      distance > 0 &&
      distance < 100
    ) {

      obstacleDetected = true;
    }

    // =================================================
    // READ IR FOG SENSOR
    // =================================================

    int fogSensorValue =
      analogRead(IR_PIN);

    // =================================================
    // FOG CLASSIFICATION
    // =================================================

    float safeSpeed = 0;

    bool fogAlert = false;

    uint8_t fogLevel =
      classifyFog(
        fogSensorValue,
        safeSpeed,
        fogAlert
      );

    // =================================================
    // CREATE DATA PACKET
    // =================================================

    VehicleData data;

    data.messageType = MSG_VEHICLE;
    data.senderID = NODE_ID;

    data.obstacleDistance =
      distance;

    data.accelX =
      accel.acceleration.x;

    data.accelY =
      accel.acceleration.y;

    data.accelZ =
      accel.acceleration.z;

    data.gyroX =
      gyro.gyro.x;

    data.gyroY =
      gyro.gyro.y;

    data.gyroZ =
      gyro.gyro.z;

    data.potentiometerValue =
      potValue;

    data.fogSensorValue =
      fogSensorValue;

    data.fogLevel =
      fogLevel;

    data.safeSpeed =
      safeSpeed;

    data.obstacleDetected =
      obstacleDetected;

    data.fogAlert =
      fogAlert;

    // =================================================
    // DISPLAY
    // =================================================

    Serial.println();
    Serial.println("--------------------------------");

    Serial.print("Distance: ");
    Serial.print(distance);
    Serial.println(" cm");

    Serial.print("Potentiometer: ");
    Serial.println(potValue);

    Serial.print("IR value: ");
    Serial.println(fogSensorValue);

    // -------------------------------------------------
    // FOG MESSAGE
    // -------------------------------------------------

    if (fogLevel == FOG_SEVERE) {

      Serial.println("FOG: VERY DENSE FOG");
      Serial.println("ALERT: REDUCE SPEED");
      Serial.print("Prototype safe speed: ");
      Serial.print(safeSpeed);
      Serial.println(" km/h");

    }

    else if (fogLevel == FOG_MEDIUM) {

      Serial.println("FOG: MEDIUM FOG");
      Serial.println("ALERT: REDUCE SPEED");
      Serial.print("Prototype safe speed: ");
      Serial.print(safeSpeed);
      Serial.println(" km/h");

    }

    else {

      Serial.println("FOG: VISIBILITY SAFE");
      Serial.print("Prototype safe speed: ");
      Serial.print(safeSpeed);
      Serial.println(" km/h");
    }

    // -------------------------------------------------
    // OBSTACLE
    // -------------------------------------------------

    if (obstacleDetected) {

      Serial.println("OBSTACLE DETECTED");

    } else {

      Serial.println("PATH CLEAR");
    }

    // =================================================
    // SEND TO VEHICLE 2
    // =================================================

    esp_err_t result = esp_now_send(
      vehicle2MAC,
      (uint8_t *)&data,
      sizeof(data)
    );

    if (result != ESP_OK) {

      Serial.print(
        "Vehicle 2 send error: "
      );

      Serial.println(result);
    }
  }
}