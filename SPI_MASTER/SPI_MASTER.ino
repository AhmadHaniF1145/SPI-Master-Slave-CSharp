#include <SPI.h>
#include <EEPROM.h>
#include <LiquidCrystal.h>

LiquidCrystal lcd(12, 11, 5, 4, 3, 2);

// ------------------- PIN SPI -------------------
#define CS_S2 7
#define CS_S3 6

// ------------------- UART PC -------------------
#define PC Serial
const long BAUD = 9600;

// ------------------- EEPROM SLOT -------------------
#define SLOT_A 0
#define SLOT_B 10
#define SLOT_IDX 20
byte slotIndex = 0;

// ------------------- Buffer Data -------------------
byte s2_cnt = 0, s2_ovf = 0, s2_stat = 0;
byte s3_pwm = 0;
int  s3_adc = 0;

// ------------------- Timing -------------------
unsigned long lastPoll = 0;
const unsigned long POLL_MS = 10;

// ==================================================
// ================ EEPROM Functions ================
// ==================================================
struct NodeData {
  byte cnt, ovf, stat, pwm;
  int adc;
};
NodeData bufA, bufB;

void writeEEP(NodeData data) {
  int base = slotIndex ? SLOT_B : SLOT_A;
  EEPROM.put(base, data);
  slotIndex ^= 1;
  EEPROM.put(SLOT_IDX, slotIndex);
}

bool readEEP(NodeData &data) {
  int base = slotIndex ? SLOT_A : SLOT_B;
  EEPROM.get(base, data);
  return true;
}

// ==================================================
// ================= SPI Functions ==================
// ==================================================
byte spiRead(byte csPin, byte cmd) {
  digitalWrite(csPin, LOW);
  delayMicroseconds(3);
  SPI.transfer(cmd);
  delayMicroseconds(25);
  byte val = SPI.transfer(0x00);
  delayMicroseconds(3);
  digitalWrite(csPin, HIGH);
  return val;
}

void reqSlave2() {
  s2_cnt  = spiRead(CS_S2, 0xA1);
  s2_ovf  = spiRead(CS_S2, 0xA2);
  s2_stat = spiRead(CS_S2, 0xA3);
}

void reqSlave3() {
  digitalWrite(CS_S3, LOW);
  delayMicroseconds(3);
  SPI.transfer(0xB1);
  delayMicroseconds(25);
  s3_pwm = SPI.transfer(0x00);
  delayMicroseconds(25);
  byte adcHigh = SPI.transfer(0x00);
  delayMicroseconds(25);
  byte adcLow = SPI.transfer(0x00);
  digitalWrite(CS_S3, HIGH);
  s3_adc = ((int)adcHigh << 8) | adcLow;
}

// ==================================================
// ================= LCD Display ====================
// ==================================================
void displayLCD() {
  lcd.setCursor(0,0);
  lcd.print("PB1 Cnt:");
  lcd.print(s2_cnt);
  lcd.print(" LED:");
  if (s2_stat & 0x02) lcd.print("BLK ");
  else if (s2_stat & 0x01) lcd.print("ON  ");
  else lcd.print("OFF ");

  lcd.setCursor(0,1);
  lcd.print("PB1 OVF:");
  lcd.print(s2_ovf);
  lcd.print(" LED:");
  if (s2_stat & 0x02) lcd.print("BLK ");
  else if (s2_stat & 0x01) lcd.print("ON  ");
  else lcd.print("OFF ");

  lcd.setCursor(0,2);
  lcd.print("PB2 TGL:");
  lcd.print((s2_stat & 0x01) ? "ON " : "OFF ");
  lcd.print(" LED:");
  if (s2_stat & 0x02) lcd.print("BLK ");
  else if (s2_stat & 0x01) lcd.print("ON  ");
  else lcd.print("OFF ");

  // === perubahan di sini ===
  lcd.setCursor(0,3);
  lcd.print("POT ADC:");
  lcd.print(s3_adc);
  lcd.print(" PWM:");
  lcd.print(s3_pwm);
  lcd.print("   ");  // hapus sisa digit
}


// ==================================================
// ================ Serial Command =================
// ==================================================
void printHelp() {
  PC.println(F("=== SPI Master Command List ==="));
  PC.println(F("aa  -> all slaves data"));
  PC.println(F("2a  -> slave2 all | 3a  -> slave3 all"));
  PC.println(F("2x  -> S2 counter+overflow | 2y -> toggle | 2z -> LED status"));
  PC.println(F("3x  -> S3 ADC | 3y -> S3 PWM | 3z -> S3 LED status"));
  PC.println(F("help -> show this help"));
}

void handlePC() {
  if (!PC.available()) return;
  String s = PC.readStringUntil('\n'); s.trim();

  if (s == "help" || s == "?") { printHelp(); return; }

  // --- Request all data fresh ---
  if (s == "aa" || s == "2a" || s == "3a" ||
      s == "2x" || s == "2y" || s == "2z" ||
      s == "3x" || s == "3y" || s == "3z") {

    reqSlave2();
    reqSlave3();
    displayLCD();

    NodeData d = { s2_cnt, s2_ovf, s2_stat, s3_pwm, s3_adc };
    writeEEP(d);

    if (s == "aa") {
      PC.print(F("S2: Cnt=")); PC.print(s2_cnt);
      PC.print(F(" Ovf=")); PC.print(s2_ovf);
      PC.print(F(" Stat=")); PC.print(s2_stat);
      PC.print(F(" | S3: PWM=")); PC.print(s3_pwm);
      PC.print(F(" ADC=")); PC.println(s3_adc);
    } else if (s == "2a") {
      PC.print(F("S2 All -> Cnt=")); PC.print(s2_cnt);
      PC.print(F(" Ovf=")); PC.print(s2_ovf);
      PC.print(F(" Stat=")); PC.println(s2_stat);
    } else if (s == "3a") {
      PC.print(F("S3 All -> PWM=")); PC.print(s3_pwm);
      PC.print(F(" ADC=")); PC.println(s3_adc);
    } else if (s == "2x") {
      PC.print(F("S2 Counter=")); PC.print(s2_cnt);
      PC.print(F(" Overflow=")); PC.println(s2_ovf);
    } else if (s == "2y") {
      PC.print(F("S2 Toggle State="));
      PC.println((s2_stat & 0x01) ? "ON" : "OFF");
    } else if (s == "2z") {
      PC.print(F("S2 LED Status="));
      if (s2_stat & 0x02) PC.println("BLINKING");
      else if (s2_stat & 0x01) PC.println("ON");
      else PC.println("OFF");
    } else if (s == "3x") {
      PC.print(F("S3 ADC=")); PC.println(s3_adc);
    } else if (s == "3y") {
      PC.print(F("S3 PWM=")); PC.println(s3_pwm);
    } else if (s == "3z") {
      PC.print(F("S3 LED=")); PC.println(s3_pwm > 0 ? "ON" : "OFF");
    }
  }
}

// ==================================================
// ===================== SETUP ======================
// ==================================================
void setup() {
  lcd.begin(20, 4);
  SPI.begin();
  SPI.setClockDivider(SPI_CLOCK_DIV16);
  SPI.setDataMode(SPI_MODE0);
  pinMode(53, OUTPUT);
  digitalWrite(53, HIGH);
  pinMode(CS_S2, OUTPUT);
  pinMode(CS_S3, OUTPUT);
  digitalWrite(CS_S2, HIGH);
  digitalWrite(CS_S3, HIGH);

  PC.begin(BAUD);
  EEPROM.get(SLOT_IDX, slotIndex);
  NodeData old;
  if (readEEP(old)) {
    s2_cnt = old.cnt; s2_ovf = old.ovf;
    s2_stat = old.stat; s3_pwm = old.pwm; s3_adc = old.adc;
  }
  displayLCD();
  printHelp();  
}

// ==================================================
// ===================== LOOP =======================
// ==================================================
void loop() {
  handlePC();
  unsigned long now = millis();
  if (now - lastPoll >= POLL_MS) {
    lastPoll = now;
    reqSlave2();
    reqSlave3();
    displayLCD();
  }
}
