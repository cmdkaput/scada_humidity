#include <Arduino.h>
#include <DHT.h>
#include <Servo.h> 
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include "mqtt_config.h"

#define PIN_DHT        D8
#define PIN_SERVO      D3
#define PIN_LED_R      D0
#define PIN_LED_B      D5
#define PIN_LED_G      D7
#define PIN_BTN_DRY    D4
#define PIN_BTN_WET    D6

const long INTERVAL_SENSOR = 1500; 
const long INTERVAL_SCREEN = 500;
const long INTERVAL_MQTT = 2000;

const int ANGLE_CLOSED  = 0;   
const int ANGLE_NEUTRAL = 90;   
const int ANGLE_OPEN    = 180;  

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 32
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);

DHT dht(PIN_DHT, DHT22); 
Servo myServo;

unsigned long previousMillisSensor = 0;
unsigned long previousMillisScreen = 0;
unsigned long previousMillisMQTT = 0;

float humidity = 0;
float temperature = 0;
int currentServoAngle = -1;

bool modeDehumidifyOn = false; 
bool modeHumidifyOn = false;   
bool btnDryState = HIGH;
bool lastBtnDryState = HIGH;
unsigned long lastDebounceTime1 = 0;

bool btnWetState = HIGH;
bool lastBtnWetState = HIGH;
unsigned long lastDebounceTime2 = 0;
const unsigned long debounceDelay = 25; 

void setServo(int angle) {
  if (angle != currentServoAngle) {
    myServo.write(angle);
    currentServoAngle = angle;
  }
}

void setup() {
  Serial.begin(115200);
  
  if(!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    Serial.println(F("Screen failed"));
    for(;;);
  }
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(WHITE);
  display.setCursor(0, 0);
  display.println("System Starting...");
  display.display();
  delay(500);

  pinMode(PIN_LED_R, OUTPUT);
  pinMode(PIN_LED_B, OUTPUT);
  pinMode(PIN_LED_G, OUTPUT);
  pinMode(PIN_BTN_DRY, INPUT_PULLUP); 
  pinMode(PIN_BTN_WET, INPUT_PULLUP); 
  
  dht.begin();
  myServo.attach(PIN_SERVO);
  setServo(ANGLE_NEUTRAL); 

  display.println("Connecting WiFi...");
  display.display();
  
  setup_wifi();
  client.setServer(mqtt_server, 1883);

  display.println("Ready!");
  display.display();
  delay(1000);
}

void loop() {
  unsigned long currentMillis = millis();

  if (!client.connected()) {
    if (currentMillis - lastReconnectAttempt > 5000) {
      lastReconnectAttempt = currentMillis;
      Serial.print("Trying MQTT... ");
      if (reconnect()) {
        lastReconnectAttempt = 0;
      } else {
        Serial.println("failed (will try later)");
      }
    }
  } else {
    client.loop();
  }
  
  
  bool conditionWet = (humidity > 75);
  bool conditionDry = (humidity < 45);
  bool conditionNormal = (!conditionWet && !conditionDry);

  int reading1 = digitalRead(PIN_BTN_DRY);
  if (reading1 != lastBtnDryState) lastDebounceTime1 = currentMillis;
  if ((currentMillis - lastDebounceTime1) > debounceDelay) {
    if (reading1 != btnDryState) {
      btnDryState = reading1;
      if (btnDryState == LOW) {
        if (conditionWet) {
            modeDehumidifyOn = !modeDehumidifyOn;
            modeHumidifyOn = false;
        }
      }
    }
  }
  lastBtnDryState = reading1;

  int reading2 = digitalRead(PIN_BTN_WET);
  if (reading2 != lastBtnWetState) lastDebounceTime2 = currentMillis;
  if ((currentMillis - lastDebounceTime2) > debounceDelay) {
    if (reading2 != btnWetState) {
      btnWetState = reading2;
      if (btnWetState == LOW) { 
         if (conditionDry) {
             modeHumidifyOn = !modeHumidifyOn;
             modeDehumidifyOn = false;
         }
      }
    }
  }
  lastBtnWetState = reading2;

  if (currentMillis - previousMillisSensor >= INTERVAL_SENSOR) {
    previousMillisSensor = currentMillis;
    float h = dht.readHumidity(); 
    float t = dht.readTemperature();
    
    if (!isnan(h) && !isnan(t)) {
      humidity = h;
      temperature = t;
      
      if (h >= 45 && h <= 75) {
          modeDehumidifyOn = false;
          modeHumidifyOn = false;
      }
      if (h < 45) modeDehumidifyOn = false;
      if (h > 75) modeHumidifyOn = false;
    }
  }

  bool r = LOW;
  bool b = LOW;
  bool g = LOW;
  int angle = ANGLE_NEUTRAL;
  String currentStatus = "NORMAL";

  if (conditionNormal) {
      g = HIGH;
      angle = ANGLE_NEUTRAL; 
      currentStatus = "NORMAL";
  }
  else if (conditionWet) {
      if (modeDehumidifyOn) {
          r = HIGH;           
          angle = ANGLE_OPEN; 
          currentStatus = "DRYING_ON";
      } else {
          if ((currentMillis / 500) % 2 == 0) r = HIGH; 
          angle = ANGLE_NEUTRAL; 
          currentStatus = "WET_WARNING";
      }
  }
  else if (conditionDry) {
      if (modeHumidifyOn) {
          b = HIGH;             
          angle = ANGLE_CLOSED; 
          currentStatus = "HUMIDIFYING";
      } else {
          if ((currentMillis / 500) % 2 == 0) b = HIGH; 
          angle = ANGLE_NEUTRAL;
          currentStatus = "DRY_WARNING";
      }
  }

  digitalWrite(PIN_LED_R, r);
  digitalWrite(PIN_LED_B, b);
  digitalWrite(PIN_LED_G, g);
  setServo(angle);

  // --- ЕКРАН ---
  if (currentMillis - previousMillisScreen >= INTERVAL_SCREEN) {
    previousMillisScreen = currentMillis;
    display.clearDisplay();
    display.setTextColor(WHITE);
    display.setTextSize(1);
    display.setCursor(0, 0);
    display.print("T:"); display.print(temperature, 1);
    display.setCursor(64, 0);
    display.print("H:"); display.print(humidity, 0); display.print("%");
    display.setCursor(0, 16);
    display.print(currentStatus); 
    display.display();
  }
  if (currentMillis - previousMillisMQTT >= INTERVAL_MQTT) {
    previousMillisMQTT = currentMillis;
    sendSensorData(temperature, humidity, angle, currentStatus);
  }
}