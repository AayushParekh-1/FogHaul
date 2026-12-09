// REFERENCE SNAPSHOT: Vehicle 2 receiver firmware supplied in the chat.
// Not yet reconciled with Vehicle 1 packet definitions or tested.
#include <WiFi.h>
#include <esp_now.h>

#define NODE_ID 1
#define MSG_WORKER 1
#define MSG_ACK 2
#define MSG_VEHICLE 3
#define FOG_SAFE 0
#define FOG_MEDIUM 1
#define FOG_SEVERE 2

// Replace with the actual Worker ESP32 station MAC.
uint8_t workerMAC[] = {0xXX,0xXX,0xXX,0xXX,0xXX,0xXX};

typedef struct { uint8_t messageType; uint8_t senderID; } WorkerMessage;
typedef struct { uint8_t messageType; uint8_t senderID; } AckMessage;
typedef struct {
  uint8_t messageType; uint8_t senderID;
  float obstacleDistance;
  float accelX, accelY, accelZ;
  float gyroX, gyroY, gyroZ;
  int potentiometerValue;
  int fogSensorValue;
  uint8_t fogLevel;
  float safeSpeed;
  bool obstacleDetected;
  bool fogAlert;
} VehicleData;

void onDataSent(const wifi_tx_info_t *info, esp_now_send_status_t status) {
  Serial.println(status == ESP_NOW_SEND_SUCCESS ? "ACK sent successfully" : "ACK send failed");
}

void onDataRecv(const esp_now_recv_info_t *info, const uint8_t *incomingData, int len) {
  if (len < 2) return;
  const uint8_t type = incomingData[0];
  if (type == MSG_WORKER && len == sizeof(WorkerMessage)) {
    WorkerMessage msg; memcpy(&msg, incomingData, sizeof(msg));
    if (msg.senderID != 2) return;
    AckMessage ack{MSG_ACK, NODE_ID};
    esp_now_send(workerMAC, reinterpret_cast<uint8_t*>(&ack), sizeof(ack));
    Serial.println("Worker detected; ACK transmitted");
  } else if (type == MSG_VEHICLE && len == sizeof(VehicleData)) {
    VehicleData data; memcpy(&data, incomingData, sizeof(data));
    if (data.senderID != 0) return;
    Serial.println("--- DATA FROM VEHICLE 1 ---");
    Serial.printf("Obstacle distance: %.2f cm\n", data.obstacleDistance);
    Serial.printf("Obstacle: %s\n", data.obstacleDetected ? "YES" : "NO");
    Serial.printf("Fog ADC: %d | Fog level: %u | Prototype safe-speed label: %.1f km/h\n", data.fogSensorValue, data.fogLevel, data.safeSpeed);
    Serial.printf("Potentiometer: %d\n", data.potentiometerValue);
    Serial.printf("Accel (m/s^2): %.2f, %.2f, %.2f\n", data.accelX, data.accelY, data.accelZ);
    Serial.printf("Gyro (rad/s): %.2f, %.2f, %.2f\n", data.gyroX, data.gyroY, data.gyroZ);
  }
}

bool addWorkerPeer() {
  if (esp_now_is_peer_exist(workerMAC)) return true;
  esp_now_peer_info_t peer{}; memcpy(peer.peer_addr, workerMAC, 6);
  peer.channel = 0; peer.encrypt = false;
  return esp_now_add_peer(&peer) == ESP_OK;
}

void setup() {
  Serial.begin(115200); WiFi.mode(WIFI_STA);
  if (esp_now_init() != ESP_OK) { Serial.println("ESP-NOW init failed"); while (true) delay(1000); }
  esp_now_register_send_cb(onDataSent); esp_now_register_recv_cb(onDataRecv);
  if (!addWorkerPeer()) Serial.println("Warning: worker peer could not be added");
  Serial.print("Vehicle 2 MAC: "); Serial.println(WiFi.macAddress());
  Serial.println("Vehicle 2 receiver ready");
}
void loop() { delay(100); }
