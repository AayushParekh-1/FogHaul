// REFERENCE SNAPSHOT: Worker ESP32 transmitter/ACK indicator supplied in chat.
// This is an alternative worker sketch; the dump contains two similar variants.
#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>
#define CHANNEL 1
#define WORKER_ID 2
#define MSG_WORKER 1
#define MSG_ACK 2
#define LED_PIN 2
uint8_t broadcastAddress[] = {0xFF,0xFF,0xFF,0xFF,0xFF,0xFF};
typedef struct { uint8_t messageType; uint8_t senderID; } WorkerMessage;
typedef struct { uint8_t messageType; uint8_t senderID; } AckMessage;
volatile bool vehicle1Detected=false, vehicle2Detected=false;
volatile unsigned long vehicle1AckTime=0, vehicle2AckTime=0;
void onDataSent(const wifi_tx_info_t *info, esp_now_send_status_t status) {
  Serial.println(status == ESP_NOW_SEND_SUCCESS ? "Worker broadcast sent" : "Worker broadcast failed");
}
void onDataRecv(const esp_now_recv_info_t *info,const uint8_t *incomingData,int len) {
  if (len != sizeof(AckMessage)) return; AckMessage ack; memcpy(&ack,incomingData,sizeof(ack));
  if (ack.messageType != MSG_ACK) return;
  if (ack.senderID==0) { vehicle1Detected=true; vehicle1AckTime=millis(); }
  else if (ack.senderID==1) { vehicle2Detected=true; vehicle2AckTime=millis(); }
}
void setup() {
  Serial.begin(115200); pinMode(LED_PIN,OUTPUT); digitalWrite(LED_PIN,LOW); WiFi.mode(WIFI_STA);
  esp_wifi_set_channel(CHANNEL,WIFI_SECOND_CHAN_NONE);
  if (esp_now_init()!=ESP_OK) { Serial.println("ESP-NOW init failed"); while(true) delay(1000); }
  esp_now_register_send_cb(onDataSent); esp_now_register_recv_cb(onDataRecv);
  esp_now_peer_info_t peer{}; memcpy(peer.peer_addr,broadcastAddress,6); peer.channel=CHANNEL; peer.encrypt=false;
  if (!esp_now_is_peer_exist(broadcastAddress) && esp_now_add_peer(&peer)!=ESP_OK) { Serial.println("Broadcast peer add failed"); while(true) delay(1000); }
  Serial.print("Worker MAC: "); Serial.println(WiFi.macAddress()); Serial.println("Worker transmitter ready");
}
void loop() {
  static unsigned long lastSend=0; unsigned long now=millis();
  if (now-lastSend>=1000) { lastSend=now; WorkerMessage msg{MSG_WORKER,WORKER_ID};
    esp_err_t result=esp_now_send(broadcastAddress,reinterpret_cast<uint8_t*>(&msg),sizeof(msg));
    if(result!=ESP_OK) Serial.printf("Worker send error: %d\n",result);
  }
  bool v1=vehicle1Detected && (now-vehicle1AckTime<2000);
  bool v2=vehicle2Detected && (now-vehicle2AckTime<2000);
  digitalWrite(LED_PIN,(v1||v2)?HIGH:LOW); delay(10);
}
