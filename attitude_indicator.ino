#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7735.h>
#include <SPI.h>
#include <math.h>

// --- DISPLAY PINS ---
#define TFT_CS   6
#define TFT_DC   7
#define TFT_RST  10
#define TFT_MOSI 11
#define TFT_SCLK 12

// --- HARDWARE PINS ---
#define CALIBRATE_BTN 4  // Your breadboard button
#define BUZZER_PIN 5     // Your 3-pin buzzer

// --- BUZZER LOGIC (Active-Low) ---
const int BUZZ_ON = LOW;   
const int BUZZ_OFF = HIGH; 

// --- WARNING LIMITS ---
const float CRITICAL_PITCH = 45.0; 
const float CRITICAL_ROLL  = 60.0; 

Adafruit_ST7735 tft = Adafruit_ST7735(TFT_CS, TFT_DC, TFT_MOSI, TFT_SCLK, TFT_RST);
GFXcanvas16 canvas(160, 128); 

const int MPU_ADDR = 0x68;

// Sensor variables
int16_t ax, ay, az, gx, gy, gz;

// Calibration offsets
float gyroBiasX = 0, gyroBiasY = 0;
float pitchOffset = 0, rollOffset = 0;

// Filtered angles
float pitch = 0;
float roll = 0;

// Timing variables
unsigned long lastLoopTime = 0;
unsigned long lastFrameTime = 0;
unsigned long lastTextUpdate = 0;
unsigned long lastBeepTime = 0;

int displayPitch = 0;
int displayRoll = 0;
bool buzzerState = false;

// Guaranteed raw communication function
void readMPU() {
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(0x3B); 
  Wire.endTransmission(false);
  
  Wire.requestFrom(MPU_ADDR, 14, true); 

  ax = Wire.read() << 8 | Wire.read();
  ay = Wire.read() << 8 | Wire.read();
  az = Wire.read() << 8 | Wire.read();
  Wire.read(); Wire.read(); // Skip temp
  gx = Wire.read() << 8 | Wire.read();
  gy = Wire.read() << 8 | Wire.read();
  gz = Wire.read() << 8 | Wire.read();
}

void calibrateSensors() {
  // 1. Force the buzzer completely OFF
  digitalWrite(BUZZER_PIN, BUZZ_OFF);
  buzzerState = false;

  // 2. Draw calibration warning
  canvas.fillScreen(ST77XX_BLACK);
  canvas.setTextColor(ST77XX_WHITE);
  canvas.setTextSize(1);
  canvas.setCursor(20, 50);
  canvas.print("Calibrating...");
  canvas.setCursor(20, 65);
  canvas.print("Leave it flat!");
  tft.drawRGBBitmap(0, 0, canvas.getBuffer(), 160, 128);

  // 3. Wait 1 second so you can take your hand away from the button
  delay(1000); 

  // 4. Calibrate
  long sumGX = 0, sumGY = 0;
  float sumPitchAcc = 0, sumRollAcc = 0;
  
  for (int i = 0; i < 100; i++) {
    readMPU(); 
    sumGX += gx;
    sumGY += gy;
    sumPitchAcc += atan2(-ax, sqrt((float)ay * ay + (float)az * az)) * 180.0 / PI;
    sumRollAcc  += atan2(ay, az) * 180.0 / PI;
    delay(10);
  }

  gyroBiasX = sumGX / 100.0;
  gyroBiasY = sumGY / 100.0;
  pitchOffset = sumPitchAcc / 100.0;
  rollOffset = sumRollAcc / 100.0;

  pitch = 0;
  roll = 0;
}

void setup(void) {
  Serial.begin(115200);
  
  // ==========================================
  // BUG FIX: INITIALIZE SCREEN FIRST
  // ==========================================
  tft.initR(INITR_BLACKTAB);
  tft.setRotation(1);
  tft.fillScreen(ST77XX_BLACK);
  tft.setTextColor(ST77XX_WHITE);
  tft.setCursor(10, 10);
  tft.print("System Booting...");

  // Set up pins
  pinMode(CALIBRATE_BTN, INPUT_PULLUP);
  pinMode(BUZZER_PIN, OUTPUT);

  // Force buzzer off immediately
  digitalWrite(BUZZER_PIN, BUZZ_OFF);

  // I2C Setup with Safety Timeout (Prevents Freezing)
  Wire.begin(8, 9);
  Wire.setClock(400000); 
  Wire.setTimeOut(150); 

  // Wake up MPU
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(0x6B); 
  Wire.write(0);    
  Wire.endTransmission(true);

  // Quick power-on beep to test
  digitalWrite(BUZZER_PIN, BUZZ_ON);
  delay(150);
  digitalWrite(BUZZER_PIN, BUZZ_OFF);

  calibrateSensors();
  
  lastLoopTime = millis();
}

void loop() {
  // --- EXTERNAL BUTTON CHECK ---
  if (digitalRead(CALIBRATE_BTN) == LOW) {
    calibrateSensors();
    lastLoopTime = millis(); 
    return; 
  }

  unsigned long currentTime = millis();
  float dt = (currentTime - lastLoopTime) / 1000.0;
  lastLoopTime = currentTime;

  readMPU();

  float pitchAcc = (atan2(-ax, sqrt((float)ay * ay + (float)az * az)) * 180.0 / PI) - pitchOffset;
  float rollAcc  = (atan2(ay, az) * 180.0 / PI) - rollOffset;

  float gyroPitchRate = (gy - gyroBiasY) / 131.0; 
  float gyroRollRate  = (gx - gyroBiasX) / 131.0;

  pitch = 0.98 * (pitch + gyroPitchRate * dt) + 0.02 * pitchAcc;
  roll  = 0.98 * (roll  + gyroRollRate * dt)  + 0.02 * rollAcc;

  // --- CHECK IF IN DANGER ---
  bool isWarning = (abs(pitch) > CRITICAL_PITCH || abs(roll) > CRITICAL_ROLL);

  // --- BUZZER LOGIC ---
  if (isWarning) {
    if (currentTime - lastBeepTime > 150) {
      lastBeepTime = currentTime;
      buzzerState = !buzzerState; // Toggle state
      digitalWrite(BUZZER_PIN, buzzerState ? BUZZ_ON : BUZZ_OFF);
    }
  } else {
    // Safe attitude, force buzzer off
    if (buzzerState) {
      digitalWrite(BUZZER_PIN, BUZZ_OFF);
      buzzerState = false;
    }
  }

  // --- DRAWING ROUTINE (~30 FPS) ---
  if (currentTime - lastFrameTime >= 33) {
    lastFrameTime = currentTime;

    float pitchScale = 1.2; 
    int centerY = 64 - (pitch * pitchScale); 
    
    float angleRad = roll * PI / 180.0;
    float cosR = cos(angleRad);
    float sinR = sin(angleRad);
    
    int edgeOffset = tan(constrain(roll, -85, 85) * PI / 180.0) * 80;
    int yLeft  = centerY - edgeOffset;
    int yRight = centerY + edgeOffset;

    canvas.fillScreen(0xA145); 

    canvas.fillTriangle(0, 0, 160, 0, 160, yRight, ST77XX_BLUE);
    canvas.fillTriangle(0, 0, 160, yRight, 0, yLeft, ST77XX_BLUE);

    uint16_t horizonColor = isWarning ? ST77XX_RED : ST77XX_WHITE;
    canvas.drawLine(0, yLeft, 160, yRight, horizonColor);

    canvas.setTextSize(1);
    canvas.setTextColor(ST77XX_WHITE);

    // Draw Pitch Ladder
    for (int p = -90; p <= 90; p += 30) {
      if (p == 0) continue; 

      int lineY = 64 - ((pitch - p) * pitchScale);
      
      if (lineY > -20 && lineY < 148) {
        int halfWidth = (abs(p) == 90) ? 30 : 15; 
        
        int x1 = 80 - (halfWidth * cosR);
        int y1 = lineY + (halfWidth * sinR);
        int x2 = 80 + (halfWidth * cosR);
        int y2 = lineY - (halfWidth * sinR);
        
        canvas.drawLine(x1, y1, x2, y2, ST77XX_WHITE);

        int textOffset = (p < 0) ? 20 : 14; 
        canvas.setCursor(x1 - textOffset, y1 - 3);
        canvas.print(p);
      }
    }

    // Aircraft Symbol
    canvas.drawLine(60, 64, 75, 64, ST77XX_YELLOW);
    canvas.drawLine(85, 64, 100, 64, ST77XX_YELLOW);
    canvas.drawCircle(80, 64, 3, ST77XX_YELLOW);

    // Text Overlay
    if (currentTime - lastTextUpdate > 200) {
      displayPitch = (int)pitch;
      displayRoll = (int)roll;
      lastTextUpdate = currentTime;
    }
    
    canvas.setTextColor(horizonColor); 
    canvas.setCursor(2, 2);
    canvas.print("P:");
    canvas.print(displayPitch);

    canvas.setCursor(2, 12);
    canvas.print("R:");
    canvas.print(displayRoll);

    // --- DRAW ON-SCREEN WARNING ---
    if (isWarning) {
      canvas.setTextColor(ST77XX_RED);
      canvas.setTextSize(2); 
      canvas.setCursor(35, 20); 
      canvas.print("WARNING!");
    }

    // Push frame buffer to screen
    tft.drawRGBBitmap(0, 0, canvas.getBuffer(), 160, 128);
  }
}
