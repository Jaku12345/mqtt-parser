
# Project overview
This repository contains the source code of a MQTT broker message parser. The MQTT application layer protocol is used in this project for simulating communication between a client and different IoT devices that send telemetry data. The program efficiently parses a large amount of simulated messages from multiple devices.

# Design

The program uses multiple threads. One thread is used for receiving messages from the MQTT broker, and another is used for parsing messages, generating a summary and sending alerts to appropriate topics. A single-consumer, single-producer lock-free ring buffer is implemented to enable fast parsing of multiple messages without the use of heavy mutexes. After a disconnect or a interrupt from the keyboard is received, a summary of all connected devices is shown. The summary of the devices is stored inside a dynamic hash map. This allows faster updates, and a dynamic run-time size of devices. Additionally, the elapsed time since the last message for a previously connected device is displayed. Thresholds can be configured through command-line arguments. The program continues to operate after a disconnect, trying to initiate a new connection every 3 seconds.

# Required dependencies

1. Install paho-mqtt.
```
sudo dnf install python pip
pip install paho-mqtt
```
2. Installing Mosquitto
```
sudo dnf install mosquitto
sudo systemctl enable --now mosquitto
```
3. Installing libraries.
sudo dnf install cjson-devel
sudo dnf install mosquitto-devel

# Build instructions
Run `make all` in the `/src` directory to build the parser - `iot_monitor`.
Run `make all` in the `/sim` directory to build the simulator - `sim_pum`.

# Usage examples
Running the parser:
```
./iot_monitor -H [ip] -P [port] -o [file] -b [battery] -t [temperature] -h [humidity]
```
Provided battery argument indicates the lowest battery threshold.
Provided temperature argument indicates the highest temperature threshold.
Provided humidity argument indicates the highest humidity threshold.

Running the simulator:
```
./sim_pub
```

# MQTT topic structure and message format
In order for the program to parse the messages correctly, the messages must be sent in this format:
```
{
    "device_id": "sensor_01",
    "temperature": 19.920675277709961,
    "humidity": 16.74376106262207,
    "battery": 7,
    "timestamp": 1796674863
}
```
Messages with missing fields and messages that contain incorrect data types are rejected.
The parser program subscribes to the following topics: `iot/devices/+/telemetry`.
Example output printed by the program:
```
WARNING: low batery.
    [15:21:03] Device: sensor_01
    Temperature: 19.92 C
    Humidity: 16.74 %
    Battery: 7 %
```

The program publishes alerts to the following topics: "iot/devices/<device_id>/alert"
Example alert payload:
```
{
    "device_id": "sensor_01",
    "alert": "LOW_BATTERY",
    "value": 7,
    "timestamp": 1796674863
}
```
