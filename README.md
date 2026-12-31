# Smart Rain Sensing Cloth Rack

IIB20804 IoT Application Security, Mini Project, Group 4

An ESP32 reads a rain sensor, moves the cloth rack under cover and sounds a buzzer when it rains. Node-RED shows the readings and security alerts, and Mobius (oneM2M) stores the data.

## Folders

| Folder | Contents |
|---|---|
| `firmware/baseline` | First ESP32 code, before security was added |
| `firmware/SmartRainRack_OTA` | Current ESP32 code with signed updates and a version check |
| `firmware/sign.py` | Signs an update file |
| `gateway` | Docker Compose file, Mosquitto settings and topic rules |
| `node-red` | Flow for the rack dashboard, Mobius bridge and security page |
| `mobius` | Access control policy and the 30-day retention setting |
| `evidence` | Screenshots, named by requirement ID |

## Setup

1. Make your own certificates and put them in `gateway/mosquitto/config/certs`: `ca.crt`, `server.crt`, `server.key`, `crl.pem`, and a `.crt` and `.key` file for `rack-a` and `nodered`.
2. In `gateway`, run `docker compose up -d`.
3. Import `node-red/smart-rain-rack-flows.json` into Node-RED. It needs `node-red-dashboard` and `node-red-node-serialport`. Change the certificate paths, log file paths and COM port to match your computer.
4. In `firmware/SmartRainRack_OTA`, copy `secrets.h.example` to `secrets.h` and fill in your Wi-Fi details. Add your own `public_key.h`.
5. Use ESP32 board package 3.3.8 or newer. Versions 3.3.5 to 3.3.7 have an error that turns off the update signature check.

## Known limits

- The ESP32 sends its readings to the gateway through USB. Node-RED then publishes them through MQTT over TLS on port 8883.
- Mobius uses HTTPS but does not check client certificates.
- The update signature check needs more testing. In later tests, a changed file was rejected by the firmware image check instead.
- The dashboard has one admin account. The Node-RED editor has an admin and a read-only viewer.

## Not included

Private keys, passwords, Wi-Fi details and certificates are not in this repository.
