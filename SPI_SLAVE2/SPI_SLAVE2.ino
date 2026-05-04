#include <SPI.h>

#define PB1 9
#define PB2 6
#define LED_PIN 8

volatile byte recvData;
volatile bool received = false;

byte counter = 0;
unsigned int overflowFlag = 0;
bool ledState = false;
bool lastPB1 = HIGH;
bool lastPB2 = HIGH;

bool blinking = false;
unsigned long blinkTimer = 0;
int blinkCount = 0;

void setup() {
  pinMode(MISO, OUTPUT);
  pinMode(10, INPUT_PULLUP);
  SPCR |= _BV(SPE);
  SPI.attachInterrupt();

  pinMode(PB1, INPUT_PULLUP);
  pinMode(PB2, INPUT_PULLUP);
  pinMode(LED_PIN, OUTPUT);

  Serial.begin(9600);
  Serial.println("=== Slave 2 Ready (Mutual Lock PB1 & PB2, SPI Active) ===");
}

ISR(SPI_STC_vect) {
  recvData = SPDR;
  received = true;
}

void printStatus(const char* src) {
  String s;
  if (blinking) s = "BLINKING";
  else if (ledState) s = "ON";
  else s = "OFF";
  Serial.print(src);
  Serial.print(" | Counter=");
  Serial.print(counter);
  Serial.print(" | Overflow=");
  Serial.print(overflowFlag);
  Serial.print(" | LED=");
  Serial.println(s);
}

void loop() {
  bool currentPB1 = digitalRead(PB1);
  bool currentPB2 = digitalRead(PB2);

  // === PB1 Counter 0–5 (only if LED off) ===
  if (lastPB1 == LOW && currentPB1 == HIGH) {
    if (!blinking && !ledState) {
      counter++;
      if (counter >= 5) {
        counter = 5;
        overflowFlag++;
        blinking = true;
        blinkTimer = millis();
        blinkCount = 0;
      }
      printStatus("PB1");
    }
  }
  lastPB1 = currentPB1;

  // === Blink LED 3× non-blocking ===
  if (blinking && (millis() - blinkTimer >= 200)) {
    blinkTimer = millis();
    digitalWrite(LED_PIN, !digitalRead(LED_PIN));
    blinkCount++;
    if (blinkCount >= 6) {
      blinking = false;
      counter = 0;
      digitalWrite(LED_PIN, ledState);
      printStatus("LED");
    }
  }

  // === PB2 Toggle (only if counter=0) ===
  if (lastPB2 == LOW && currentPB2 == HIGH) {
    if (!blinking && counter == 0) {
      ledState = !ledState;
      digitalWrite(LED_PIN, ledState);
      printStatus("PB2");
    }
  }
  lastPB2 = currentPB2;

  // === SPI Response ===
  if (received) {
    if (recvData == 0xA1) {
      SPDR = counter;
    } 
    else if (recvData == 0xA2) {
      SPDR = (byte)(overflowFlag & 0xFF);
    } 
    else if (recvData == 0xA3) {
      byte status = 0;
      if (ledState) status |= 0x01;
      if (blinking) status |= 0x02;
      SPDR = status;
    }
    received = false;
  }
}
