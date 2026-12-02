// ==========================================
// โปรเจกต์: ถังขยะเปิด-ปิดอัตโนมัติ (Smart Trash Bin IoT)
// บอร์ด: ESP32
// ผู้รับผิดชอบโค้ด: พลอยใส
// ==========================================

// 1. ข้อมูลเชื่อมต่อ Blynk IoT (นำมาจากหน้าเว็บ Blynk.Cloud > Device Info)
#define BLYNK_TEMPLATE_ID "TMPLxxxxxx"
#define BLYNK_TEMPLATE_NAME "Smart Trash Bin"
#define BLYNK_AUTH_TOKEN "Your_Blynk_Auth_Token"

#define BLYNK_PRINT Serial

// 2. เรียกใช้ไลบรารีสำหรับ ESP32
#include <WiFi.h>
#include <WiFiClient.h>
#include <BlynkSimpleEsp32.h>
#include <ESP32Servo.h>

// 3. ตั้งค่าชื่อ Wi-Fi (ต้องเป็นคลื่น 2.4GHz เท่านั้น ESP32 ไม่รองรับ 5GHz)
char ssid[] = "ชื่อ_WiFi_ของคุณ";
char pass[] = "รหัสผ่าน_WiFi_ของคุณ";

// 4. กำหนดขา GPIO ของบอร์ด ESP32 (อ้างอิงตามขามาตรฐานที่เสถียรที่สุด)
const int trigPin = 5;    // ขา Trig ของเซนเซอร์ Ultrasonic ต่อเข้าขา D5 (GPIO 5)
const int echoPin = 18;   // ขา Echo ของเซนเซอร์ Ultrasonic ต่อเข้าขา D18 (GPIO 18)
const int servoPin = 13;  // ขาสัญญาณ (สีส้ม/เหลือง) ของ Servo ต่อเข้าขา D13 (GPIO 13)

// สร้างออบเจกต์ควบคุม Servo และตัวจับเวลา
Servo binServo;
BlynkTimer timer;

// ตัวแปรสำหรับคำนวณและจัดการสถานะ
long duration;
int distance = 0;
bool isBinOpen = false;
unsigned long lastDetectTime = 0;       // เก็บเวลาล่าสุดที่ตรวจพบคน
const unsigned long openDuration = 3000; // เปิดฝาค้างไว้ 3,000 มิลลิวินาที (3 วินาที)

// ฟังก์ชันอ่านค่าระยะทางจาก Ultrasonic และสั่งเปิด-ปิดฝาถัง
void checkTrashBin() {
  // ยิงคลื่นเสียง
  digitalWrite(trigPin, LOW);
  delayMicroseconds(2);
  digitalWrite(trigPin, HIGH);
  delayMicroseconds(10);
  digitalWrite(trigPin, LOW);

  // รับค่าเสียงสะท้อน (ตั้ง Timeout ไว้ 30,000 us เพื่อไม่ให้บอร์ดค้างถ้าระยะไกลเกิน)
  duration = pulseIn(echoPin, HIGH, 30000);
  
  // คำนวณระยะทางเป็นเซนติเมตร
  if (duration == 0) {
    distance = 999; // กรณีไม่มีวัตถุในระยะตรวจจับ
  } else {
    distance = duration * 0.034 / 2;
  }

  // แสดงผลใน Serial Monitor เพื่อใช้ตรวจสอบตอนทดสอบ
  Serial.print("Distance: ");
  Serial.print(distance);
  Serial.println(" cm");

  // เงื่อนไข: ถ้าคนเดินเข้าใกล้ในระยะ 1 - 30 เซนติเมตร
  if (distance > 0 && distance <= 30) {
    lastDetectTime = millis(); // รีเซ็ตเวลานับถอยหลังใหม่ตราบใดที่คนยังยืนอยู่
    if (!isBinOpen) {
      binServo.write(90); // หมุนเปิดฝาถัง 90 องศา
      isBinOpen = true;
      Serial.println("Status: OPEN");
      Blynk.virtualWrite(V1, "เปิดอยู่ (Open)"); // อัปเดตสถานะขึ้นแอปทันที
    }
  } 
  // ถ้าคนเดินออกไปแล้ว และเปิดค้างครบ 3 วินาที ให้ปิดฝา
  else if (isBinOpen && (millis() - lastDetectTime >= openDuration)) {
    binServo.write(0); // หมุนปิดฝาถัง 0 องศา
    isBinOpen = false;
    Serial.println("Status: CLOSED");
    Blynk.virtualWrite(V1, "ปิดอยู่ (Closed)"); // อัปเดตสถานะขึ้นแอปทันที
  }
}

// ฟังก์ชันส่งค่าระยะทางไปแสดงผลบนแอป Blynk (ส่งทุกๆ 1 วินาที)
void sendDataToBlynk() {
  if (distance < 400) {
    Blynk.virtualWrite(V0, distance); // ส่งค่าระยะทาง (ซม.) ไปที่ Virtual Pin V0
  }
}

void setup() {
  Serial.begin(115200); // ESP32 ใช้ความเร็ว Serial Monitor ที่ 115200

  pinMode(trigPin, OUTPUT);
  pinMode(echoPin, INPUT);

  // ตั้งค่าการทำงานของมอเตอร์ Servo บน ESP32
  ESP32PWM::allocateTimer(0);
  binServo.setPeriodHertz(50);      // ความถี่มาตรฐานของ SG90 (50Hz)
  binServo.attach(servoPin, 500, 2400); // ช่วงสัญญาณพัลส์ของ SG90
  binServo.write(0);                // สั่งให้ปิดฝาถังเริ่มต้น (0 องศา)

  // เชื่อมต่อ Wi-Fi และ Blynk
  Serial.println("Connecting to WiFi & Blynk...");
  Blynk.begin(BLYNK_AUTH_TOKEN, ssid, pass);

  // ตั้งเวลาทำงานแบบไม่บล็อกระบบ (Non-blocking)
  timer.setInterval(200L, checkTrashBin);     // ตรวจจับระยะทางทุกๆ 0.2 วินาที
  timer.setInterval(1000L, sendDataToBlynk);  // ส่งค่าเข้าแอป Blynk ทุกๆ 1 วินาที
}

void loop() {
  Blynk.run(); // รักษาการเชื่อมต่อ Blynk
  timer.run(); // รันตัวจับเวลา
}
