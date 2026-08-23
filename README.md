# ESP32 Gun Mouse

An ESP32-powered, motion-controlled Bluetooth air mouse. An MPU6050 measures hand movement, the ESP32 converts it into mouse movement over BLE, and a push button acts as the left-click trigger.

> The device appears on your computer as **ESP32 Gun**.

## Demo

[▶ Watch the ESP32 Gun Mouse working](video/Working.mp4)

## Hardware

- ESP32 DevKitC / ESP32-WROOM-32 development board
- MPU6050 IMU module
- Momentary push button
- Optional 10 kΩ pull-up resistor (the sketch uses the ESP32's internal pull-up)
- Breadboard and jumper wires
- 3.7 V–5 V battery and power switch

## Wiring

Connect the MPU6050 over I²C and wire the trigger button between GPIO 4 and ground.

| Component | ESP32 connection |
| --- | --- |
| MPU6050 VCC | 3V3 |
| MPU6050 GND | GND |
| MPU6050 SDA | GPIO 21 |
| MPU6050 SCL | GPIO 22 |
| Push button | GPIO 4 and GND |
| Battery positive | VIN through the power switch |
| Battery negative | GND |

### Circuit diagram

![Circuit diagram for the ESP32 Gun Mouse](images/Circuit.png)

### Breadboard layout

Use this build photo as the physical wiring reference after checking the pin table above.

![Breadboard wiring for the ESP32 Gun Mouse](images/Breadboard.png)

## Software setup

1. Install the Arduino IDE and add ESP32 board support.
2. Install these Arduino libraries:
   - **ESP32 BLE Mouse** (`BleMouse`)
   - **MPU6050** (with its required `I2Cdev` dependency, if prompted)
3. Open [gunmouse.ino](gunmouse.ino).
4. In the Arduino IDE, select your ESP32 board and serial port, then upload the sketch.
5. After startup, keep the device flat and still during the automatic calibration. The serial monitor (115200 baud) reports its progress.

## Use

1. Turn on the ESP32 and wait for calibration to finish.
2. On your computer or phone, pair with **ESP32 Gun** through Bluetooth.
3. Move the device to move the cursor.
4. Press the trigger button for a left mouse click.

## Tuning

The top of [gunmouse.ino](gunmouse.ino) contains the settings most useful for adjusting the feel of the air mouse:

| Setting | Effect |
| --- | --- |
| `SENSITIVITY` | Overall cursor speed |
| `X_TRIM` / `Y_TRIM` | Per-axis speed adjustment |
| `ACCEL_POWER` | How strongly fast motions accelerate the cursor |
| `DEADZONE_DPS` | Amount of small gyro noise ignored |
| `KALMAN_Q` / `KALMAN_R` | Filter responsiveness versus smoothness |

The sketch also uses a soft deadzone, Kalman filtering, and fractional-pixel accumulation to keep low-speed movement smooth.

## Power note

Use a supply compatible with your specific ESP32 development board. Check the board's VIN and regulator requirements before connecting a battery, and disconnect USB power before changing the external-power wiring.

## Project files

| Path | Description |
| --- | --- |
| [gunmouse.ino](gunmouse.ino) | ESP32 firmware |
| [images/Circuit.png](images/Circuit.png) | Circuit diagram |
| [images/Breadboard.png](images/Breadboard.png) | Breadboard reference |
| [video/Working.mp4](video/Working.mp4) | Working demonstration |
