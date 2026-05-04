#include <SPI.h>

#define POT A0
#define LED_PWM 5

volatile byte recvData;
volatile byte spiIndex = 0;
volatile bool transferActive = false;

int adcVal = 0;
byte pwmVal = 0;
byte sendBuf[3];

void setup() {
  pinMode(MISO, OUTPUT);
  pinMode(LED_PWM, OUTPUT);
  pinMode(10, INPUT_PULLUP);
  SPCR |= _BV(SPE);          // Enable SPI slave
  SPI.attachInterrupt();

  Serial.begin(9600);
  Serial.println("=== Slave 3 Ready (Stable SPI 3-byte sync) ===");
}

ISR(SPI_STC_vect) {
  recvData = SPDR; // baca data dari master

  if (!transferActive) {
    // Master baru saja kirim command
    if (recvData == 0xB1) {
      // Siapkan data baru untuk dikirim
      sendBuf[0] = pwmVal;
      sendBuf[1] = (adcVal >> 8) & 0xFF;
      sendBuf[2] = adcVal & 0xFF;
      spiIndex = 0;
      transferActive = true;
      SPDR = sendBuf[spiIndex++];  // langsung kirim byte pertama
    } else {
      SPDR = 0x00; // abaikan command lain
    }
  } 
  else {
    // Sedang kirim berurutan
    if (spiIndex < 3) {
      SPDR = sendBuf[spiIndex++];
    } else {
      transferActive = false; // selesai kirim 3 byte
      SPDR = 0x00;
    }
  }
}

void loop() {
  // Baca pot dan update LED PWM
  adcVal = analogRead(POT);
  pwmVal = map(adcVal, 0, 1023, 0, 255);
  analogWrite(LED_PWM, pwmVal);

  // Debug hanya jika berubah signifikan
  static int lastADC = -1;
  static byte lastPWM = 0;
  if (abs(adcVal - lastADC) > 2 || abs(pwmVal - lastPWM) > 1) {
    Serial.print("ADC="); Serial.print(adcVal);
    Serial.print(" | PWM="); Serial.println(pwmVal);
    lastADC = adcVal; lastPWM = pwmVal;
  }

  delay(2); // stabilisasi ADC
}
