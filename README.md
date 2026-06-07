# ESP32-S3 Aircraft Attitude Indicator (Artificial Horizon)

## 📌 Project Overview

This project implements a high-performance, real-time Aircraft Attitude Indicator (commonly known as an Artificial Horizon) utilizing an ESP32-S3 microcontroller, an MPU6050 6-axis Inertial Measurement Unit (IMU), and a 1.8-inch ST7735S SPI TFT Display. 

Designed as a robust prototype, this system replicates the core functionality of a real-world primary flight display (PFD). It dynamically calculates and visualizes aircraft pitch and roll, rendering an aviation-standard pitch ladder, rotating horizon, and real-time telemetry. Furthermore, it integrates an active safety warning system with both visual alerts and an audible active-low buzzer for critical flight attitudes.

---

## 🚀 Key Features

* Zero-Flicker Graphics Engine: Utilizes a 40KB in-memory 16-bit color canvas (double buffering) to construct the entire frame in the ESP32-S3's SRAM before pushing it to the ST7735 display via high-speed SPI.
* Sensor Fusion (Complementary Filter): Blends high-frequency gyroscope data with stable, absolute accelerometer data to eliminate gyro drift and accelerometer noise, resulting in ultra-smooth, real-time responsiveness.
* True 3D Trigonometry: Calculates pitch and roll across a full +/- 90-degree range without the mathematical gimbal lock or degradation common in linear approximations.
* Hardware-Agnostic I2C Communication: Bypasses standard restrictive IMU libraries to read raw registers directly via the Wire protocol, completely eliminating the "Sensor Not Found" errors caused by mismatched internal IDs in modern MPU6050 clones (e.g., MPU6500).
* Active Safety Warning System: Monitors telemetry against configurable aviation limits (e.g., 45-degree Pitch, 60-degree Roll). Exceeding these limits triggers a flashing red horizon, an on-screen visual warning, and an audible 150ms pulsing alarm.
* On-Demand Absolute Zeroing: Features a physical hardware interrupt button that instantly silences alarms, provides a 1-second hands-off delay, and recalibrates the sensor's resting offsets on the fly.

---

## 🛠️ Hardware Requirements

* Microcontroller: ESP32-S3 Development Board (Dual-core, abundant SRAM)
* Display: 1.8" ST7735S SPI TFT Display (128x160 Resolution)
* Sensor: MPU6050 6-Axis IMU Breakout Board
* Audio: 3-Pin Active-Low Buzzer Module
* Input: Standard Tactile Push-Button
* Misc: Breadboard, Female-to-Male & Male-to-Male jumper wires

---

## 🔌 Comprehensive Wiring & Pinout Guide

### 1. ST7735S TFT Display (High-Speed SPI)
The display requires a dedicated SPI bus. The ESP32-S3 allows flexible pin assignment, but the following configuration was mapped for optimal breadboard layout:

* VCC -> 3V3 (Primary logic power)
* GND -> GND (Common ground)
* CS -> GPIO 6 (Chip Select - Active Low)
* DC/RS -> GPIO 7 (Data/Command selector)
* RES/RST -> GPIO 10 (Hardware Reset. Note: If loose, screen stays white)
* SDA/MOSI -> GPIO 11 (SPI Master Out Slave In)
* SCL/SCLK -> GPIO 12 (SPI Clock line)
* BLK/BL -> 3V3 (Backlight power - Tied to 3.3V for always-on brightness)

### 2. MPU6050 IMU (I2C)
The IMU communicates via I2C at an accelerated clock speed of 400 kHz to minimize read latency.

* VCC -> 3V3 (Sensor logic power)
* GND -> GND (Common ground)
* SCL -> GPIO 9 (I2C Clock line)
* SDA -> GPIO 8 (I2C Data line)

### 3. Active-Low Warning Buzzer
Crucial Note: The buzzer is powered from the 5V rail rather than 3.3V to prevent high-current draw from browning out the ESP32's internal voltage regulator during alarm pulses.

* VCC -> 5V / VIN / VBUS (5-Volt power direct from USB supply)
* GND -> GND (Common ground)
* I/O -> GPIO 5 (Signal Pin - Pulls LOW to sound the alarm)

### 4. Calibration Button
The button leverages the ESP32-S3's internal pull-up resistors, eliminating the need for external resistors on the breadboard.

* Leg 1 -> GPIO 4 (Signal - Reads LOW when pressed)
* Leg 2 -> GND (Common ground)

---

## 🧠 Software Architecture & Mathematics

### Double-Buffered Graphics Engine
Embedded displays typically suffer from severe flickering when elements overlap because the CPU must clear the screen before drawing the new frame. 

This project bypasses that limitation by utilizing the Adafruit GFXcanvas16 class. A contiguous 40-kilobyte block of the ESP32-S3's SRAM is allocated to represent the 128x160 screen. The CPU performs all complex geometry calculations (sky polygons, ground rectangles, horizon lines, and pitch ladder text) invisibly in memory. Once the frame is complete, the entire 40KB buffer is pushed to the display in a single, non-blocking SPI transaction.

### True 3D Trigonometry
Rather than using linear approximations (which fail past 10 degrees of tilt), the raw accelerometer integer data (Ax, Ay, Az) is fed into standard aviation arc-tangent equations to derive absolute resting angles.

### Sensor Fusion: The Complementary Filter
Accelerometers are absolute but highly susceptible to vibration and lateral motion. Gyroscopes are incredibly fast and immune to lateral motion, but their readings drift over time due to integration errors.

This software utilizes a Complementary Filter to fuse these sensors in real-time. By calculating the delta-time between loops, the formula trusts the gyroscope for rapid, short-term changes, while constantly pulling the value back toward the accelerometer's absolute gravity vector over the long term. In this project, the filter is tuned to 0.98, heavily favoring the ultra-smooth gyroscope while dedicating 2% of the weight to correcting drift using gravity.

---

## ✈️ System Operation Guide

1. Boot Sequence
Upon providing power, the system initializes the TFT display first, immediately rendering a "System Booting..." status to confirm SPI integrity. The warning buzzer emits a rapid diagnostic pulse to verify audio functionality. The I2C bus is then brought online with a strict 150ms timeout to prevent infinite hanging if the sensor is disconnected.

2. Auto-Calibration Phase
The system automatically enters a calibration state. The buzzer is forced off, and a "Leave it flat!" warning appears. A 1-second delay allows the user to remove their hands from the breadboard to prevent vibrations. The ESP32 then samples the MPU6050 100 times, calculating the exact resting bias of the gyroscope and the physical resting angle of the accelerometer to establish a perfect 0-degree baseline.

3. Normal Flight Operation
The screen renders a blue sky, brown ground, white horizon line, and a dynamic pitch ladder with numeric labels at 30-degree intervals. The simulation runs at approximately 30 Frames Per Second (FPS). Real-time pitch and roll integer values are overlaid in the top-left corner. 

4. Critical Warning State
If the physical breadboard exceeds 45 degrees of Pitch or 60 degrees of Roll:
* The horizon line and telemetry text instantly turn Red.
* A large WARNING! alert is rendered in the upper sky region.
* The active-low buzzer begins a rapid 150ms on/off pulsing sequence.
* Once the system returns to a safe attitude, the buzzer is silenced and standard white graphics are restored.

5. On-Demand Recalibration
If the horizon drifts or the physical mounting angle of the breadboard changes, the user can press the hardware button on GPIO 4. This triggers an immediate software interrupt, returning the system to the 1-second "Leave it flat!" calibration phase before resuming normal operation.

---

## 🛠️ Troubleshooting & Common Pitfalls

* Screen remains solid white: The ESP32 is running, but the display is not receiving SPI data. Check the CS (GPIO 6) and RST (GPIO 10) wires. A loose RST wire will cause a permanent white screen.
* System freezes on "System Booting...": The ESP32 cannot find the MPU6050 IMU. Verify that SDA is on GPIO 8 and SCL is on GPIO 9. 
* Buzzer screams continuously upon power-up: You are likely using an Active-High buzzer, but the software is configured for an Active-Low module. Swap the BUZZ_ON and BUZZ_OFF logic variables in the software.
* ESP32 powers off or resets when the buzzer triggers: This is a brownout. The buzzer is drawing too much current from the ESP32's delicate 3.3V regulator. Ensure the buzzer's VCC pin is wired to the 5V / VIN pin on the board to draw power directly from the USB supply.
