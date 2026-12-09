# FogHaul — Cooperative Mine-Vehicle Safety Prototype
> Working concept: **Safe and Efficient Operation of Mine Vehicles in Fog and Low-Visibility Conditions in Open Cast Iron Ore Mines.**

FogHaul is a prototype concept for improving dumper and pedestrian-worker awareness on open-cast mine haul roads during fog and other low-visibility conditions. It combines local sensing on vehicle nodes, camera-based dehazing on Vehicle 1, and short-range cooperative messaging so telemetry and hazard information can be shared with nearby vehicle and worker nodes.

## 1. Problem being addressed

SIH Problem Statement 26007, issued for NMDC under the Ministry of Steel, concerns safe and efficient mine-vehicle operations in fog and low visibility in open-cast iron-ore mines. The SIH brief describes monsoon conditions in which visibility on haul roads can fall to approximately 3–5 metres, reducing safe dumper movement and disrupting ore haulage.

FogHaul's goal is to support operator situational awareness and coordinated hazard warnings. The prototype explores three cooperating roles:

- **Dumper / Vehicle 1:** acquires proximity, motion, simulated-speed and fog-sensor readings; captures camera footage; performs camera dehazing on a Raspberry Pi; classifies prototype fog levels; and transmits vehicle telemetry and hazard information to Vehicle 2 and the worker node.
- **Dumper / Vehicle 2:** receives Vehicle 1 telemetry and dehazed-video availability/output as supported by the setup, acquires its own sensor data, creates its own vehicle telemetry packet, sends worker-related information/acknowledgements, and displays received risk information.
- **Worker tag:** periodically broadcasts its presence and listens for acknowledgements from Vehicle 1 and Vehicle 2; an LED indicates recent acknowledgement activity. The ESP32 worker tag receives presence/alert messages, not the raw video stream.

## 2. System architecture

[FogHaul system architecture](media/FogHaul-System-Architecture.png)

### Architecture overview

- **Vehicle 1 sensing:** ultrasonic distance, MPU6050 motion/tilt, potentiometer simulated speed, and IR analog fog proxy are acquired by the ESP32.
- **Vehicle 1 camera dehazing:** a camera attached to Vehicle 1 feeds image frames to the Raspberry Pi. The Python/OpenCV Dark Channel Prior (DCP) dehazing pipeline processes the frames and serves a Flask MJPEG stream on port 5000.
- **Vehicle 1 communication:** Vehicle 1 sends its `VehicleData` telemetry and hazard information to Vehicle 2 and worker node using the cooperative communication path described by the prototype.
- **Vehicle 2:** receives Vehicle 1 data, acquires its own data, creates its own `VehicleData` packet, and sends its telemetry / worker acknowledgement information to the worker node.
- **Worker tag:** broadcasts `WorkerMessage` presence messages and listens for `AckMessage` acknowledgements from the vehicle nodes. Its LED indicates recent ACK activity.
- **Communication distinction:** ESP-NOW is used for compact telemetry, presence, and ACK messages. The dehazed camera video is an MJPEG stream served by Flask over IP networking; it is not raw video sent through ESP-NOW or directly displayed by the worker-tag ESP32.

## 3. Data flow

```mermaid
flowchart TD
  subgraph V1["Vehicle 1 — Dumper node (Sensing, Dehazing & Transmit)"]
    S1["Ultrasonic · MPU6050 · Potentiometer · IR analog fog proxy"]
    E1["ESP32 Vehicle 1<br/>Sensor acquisition · fog bands · obstacle detection"]
    C1["Camera mounted on Vehicle 1"]
    PI["Raspberry Pi<br/>Picamera2 + OpenCV DCP dehazing"]
    STREAM["Flask MJPEG dehazed stream<br/>HTTP port 5000"]
    P1["VehicleData packet<br/>telemetry + hazard information"]
    S1 --> E1
    C1 --> PI --> STREAM
    E1 --> P1
  end

  subgraph V2["Vehicle 2 — Dumper node (Receive, Sense & Transmit)"]
    E2["ESP32 Vehicle 2"]
    S2["Vehicle 2 own sensor data"]
    P2["Vehicle 2 own VehicleData packet"]
    DISPLAY["Serial telemetry / risk display"]
    E2 --> DISPLAY
    S2 --> E2 --> P2
  end

  subgraph WT["Worker tag (Presence Broadcast & ACK)"]
    W["ESP32 Worker tag"]
    WM["WorkerMessage presence broadcast"]
    ACK["ACK listener"]
    LED["Status LED — recent ACK"]
    W --> WM
    W --> ACK --> LED
  end

  P1 -->|"ESP-NOW telemetry / hazard messages"| E2
  P1 -->|"Worker alert / relevant data message"| W
  P2 -->|"Vehicle 2 telemetry / worker-related message"| W
  WM -->|"ESP-NOW broadcast"| E1
  WM -->|"ESP-NOW broadcast"| E2
  E1 -->|"AckMessage"| ACK
  E2 -->|"AckMessage"| ACK
  STREAM -.->|"IP / HTTP video stream for operator view"| OP["Operator awareness"]
  E2 -.-> OP
```

### Data flow steps

1. Vehicle 1 samples its ultrasonic sensor, MPU6050, potentiometer and IR analog input.
2. Vehicle 1 firmware labels the fog input as `SAFE`, `MEDIUM`, or `SEVERE` using prototype ADC thresholds and labels an obstacle when the ultrasonic reading is positive and below 100 cm.
3. Vehicle 1 creates a `VehicleData` packet and sends telemetry / hazard information to Vehicle 2 and the worker node through the cooperative wireless communication path.
4. The camera mounted on Vehicle 1 captures frames. The Raspberry Pi processes them using the DCP dehazing algorithm in `dehaze_stream.py`, then serves the dehazed MJPEG stream using Flask on port 5000.
5. Vehicle 2 receives Vehicle 1 data, acquires its own sensor data, and creates its own `VehicleData` telemetry packet.
6. Vehicle 2 sends its own telemetry and worker-related information to the worker node. Vehicle nodes also send `AckMessage` acknowledgements in response to worker-presence broadcasts.
7. The worker tag periodically broadcasts a `WorkerMessage` presence packet (about once per second), listens for acknowledgements from both vehicles, and keeps its LED active while a recent ACK remains within its timeout window.
8. Dehazed video is made available through the IP/HTTP stream for operator visual awareness. The worker ESP32 receives compact presence/alert/ACK messages rather than video frames.

## 4. Prototype implementation evidence

| Capability | Evidence in supplied firmware / code | Status in this repository |
|---|---|---|
| ESP32 ESP-NOW communication | Vehicle 1, Vehicle 2 and worker-tag snippets | Reference code included; needs bench validation |
| Ultrasonic distance measurement | Vehicle 1 `readDistance()` | Included in Vehicle 1 reference sketch |
| MPU6050 accelerometer / gyroscope | Vehicle 1 sensor acquisition | Included in Vehicle 1 reference sketch |
| Potentiometer speed proxy | `analogRead(POT_PIN)` | Included; it is not a calibrated vehicle-speed sensor |
| IR analog fog proxy | ADC reading and three-band threshold function | Included; thresholds require calibration and sensor validation |
| Worker presence broadcast / ACK | Worker and vehicle message handlers | Included as reference sketches |
| Vehicle 2 telemetry display | `VehicleData` receiver and Serial output | Reconstructed reference sketch included; packet definitions must match |
| Camera dehazing on Vehicle 1 | Raspberry Pi / Picamera2 / OpenCV DCP dehazing in `dehazing/dehaze_stream.py` | Implemented; validate on the target Raspberry Pi and camera |
| Flask dehazed video stream | Flask `/stream` MJPEG endpoint on port 5000 | Implemented in the supplied Python script |
| TTC / dynamic stopping-distance governor | Described as risk-assessment direction in slides | No complete calculation demonstrated in supplied code |
| Physical speed limiting / braking | Not evidenced | Not implemented / not verified |
| GNSS, radar, thermal camera, BLE | Proposal / deployment material | Not implemented in supplied code |
| Central command dashboard | Mentioned as a possible SIH outcome / platform direction | Not present in supplied code |

## 5. Hardware and software

### Components evidenced or named in the supplied materials

- ESP32 development boards (multiple nodes)
- HC-SR04-style ultrasonic distance sensing is implied by the `TRIG` / `ECHO` interface; exact model should be confirmed
- MPU6050 6-axis accelerometer/gyroscope module
- Potentiometer used as a simulated speed input
- IR analog sensor used as a fog/visibility proxy in the firmware
- Camera mounted on Vehicle 1
- Raspberry Pi for camera capture and dehazing
- Breadboard, jumper wires, USB power/programming leads and status LED
- Arduino IDE / ESP32 Arduino core
- ESP-NOW (`esp_now.h`), Wi-Fi station mode, I2C (`Wire.h`)
- Adafruit MPU6050 and Adafruit Unified Sensor libraries
- Python 3, Picamera2, OpenCV, NumPy and Flask for the dehazing stream

## 6. Firmware and software layout

```text
FogHaul-SIH26007/
├── README.md
├── firmware/
│   ├── vehicle-1/vehicle_1_reference.ino
│   ├── vehicle-2/vehicle_2_reference.ino
│   └── worker-tag/worker_tag_reference.ino
├── dehazing/
│   ├── dehaze_stream.py
│   └── README.md
├── docs/
│   ├── ARCHITECTURE.md
│   ├── BILL_OF_MATERIALS.md
│   └── PROTOCOL_RECONCILIATION.md
└── media/
    ├── FogHaul-System-Architecture.png
    ├── prototype-overview.webp
    ├── prototype-side-view.webp
    └── prototype-top-view.webp
```

### Where the dehazing code belongs

Place the supplied `dehaze_stream.py` script in the repository's `dehazing/` directory. It runs on the Raspberry Pi connected to the camera mounted on Vehicle 1; it is not ESP32 Arduino firmware.

On the Raspberry Pi, install/verify the required packages and camera support, then run:

```bash
cd FogHaul-SIH26007/dehazing
python3 dehaze_stream.py
```

The Flask server listens on port `5000`. Open `http://<RASPBERRY_PI_IP>:5000` from a device on the same network to view the stream. The actual Raspberry Pi IP and network setup must be configured for the deployment.

## 7. Setup and validation checklist

1. Install the ESP32 board support package in Arduino IDE and select the correct ESP32 board/port.
2. Install **Adafruit MPU6050** and **Adafruit Unified Sensor** libraries for the relevant vehicle firmware.
3. Confirm the ESP32 Arduino core version. The supplied callback signatures use the ESP32 core 3.x callback form (`wifi_tx_info_t` and `esp_now_recv_info_t`). Older core versions may require different callback signatures.
4. Flash each ESP32 node separately and record its station MAC address from Serial Monitor.
5. Replace all `0xXX` MAC placeholders with the correct peer addresses. Ensure all ESP-NOW nodes use a consistent Wi-Fi channel.
6. Check power and logic levels for every sensor. In particular, do not connect a 5 V ultrasonic ECHO signal directly to an ESP32 GPIO; use a suitable voltage divider or level shifter if the chosen module outputs 5 V.
7. Calibrate the fog sensor outdoors/indoors under controlled conditions and document the sensor model, orientation, ADC range and threshold direction. The current `1200` / `2500` cutoffs are illustrative prototype thresholds, not validated visibility measurements.
8. Test ultrasonic distance with known targets and record its useful range and failure behaviour.
9. Test worker broadcasts and acknowledgement timeouts for both vehicle nodes.
10. Verify packet sizes and struct definitions on every sender/receiver before enabling telemetry. Avoid changing struct field order or data types independently on different nodes.
11. On Vehicle 1's Raspberry Pi, verify Picamera2 capture, OpenCV DCP processing, and Flask MJPEG output using `python3 dehaze_stream.py`.
12. Verify the intended network path for the dehazed video stream separately from ESP-NOW telemetry/worker messages.
13. Run controlled bench tests only. Do not connect this prototype to a real mine vehicle or use its displayed speed labels as operational safety limits.

## 8. Important engineering limitations

- **Not a certified safety system.**
- **No real speed measurement.**
- **Fog proxy is not visibility.**
- **No proven stopping-distance control loop.**
- **Ultrasonic is short-range and environment-sensitive.**
- **ESP-NOW broadcast is not authenticated by these sketches.**
- **Camera dehazing improves the displayed image but is not, by itself, a validated visibility measurement or safety guarantee.**
- **The worker ESP32 is intended for compact presence/alert/ACK messages, not raw video reception.**
- **Callback concurrency needs review.**
- **Packet protocol needs consolidation.**

## 9. Source provenance

- Demo video: https://youtu.be/I4L9e-aoV38?si=R3g0CZJsDXZvuDvt
- SIH Problem Statement 26007: https://sih2026.vuce.in/ps/SIH26007

## 10. Proposed next engineering steps

- Recover the exact final firmware from each ESP32 or the original team member's laptop and replace the reference snapshots.
- Create a single shared protocol header (`protocol.h`) for message IDs, packed/versioned payloads, units, timestamps and sequence numbers.
- Add a real sensor calibration record and a pin-by-pin wiring table.
- Implement and test TTC / stopping-distance calculations as a standalone, reviewed module before integrating with any vehicle interface.
- Add stale-packet and link-loss handling, node health reporting, authenticated/encrypted peer communication and deterministic alert state transitions.
- Validate and document the Vehicle 1 Raspberry Pi camera/dehazing pipeline, stream access, and network delivery to the intended operator/vehicle viewing endpoint.
- Add demo photos/video evidence with captions tied to the exact prototype test performed.



## 11. Questions, Contact & Support

If you have any questions or queries regarding the FogHaul project, feel free to reach out to me on LinkedIn:

[Connect with me on LinkedIn](https://www.linkedin.com/in/aayush-parekh-25764131a/)

If you find this project useful or interesting, **GitHub stars are appreciated!** ⭐

## License
MIT
