// Programme du second processeur (RP2040) du SenseCAP Indicator, repris de Seeed Studio, indicator_rp2040 v1.0.1, GPL-3.0 :
// https://github.com/Seeed-Solution/SenseCAP_Indicator_RP2040
// MeshLink V1.00 - (c) 2026 F5PBG - GPL v3 : ajoute les commandes de sonnerie, traitees par le second coeur pour ne pas attendre les capteurs.
#include <Arduino.h>
#include <SensirionI2CSgp40.h>
#include <SensirionI2cScd4x.h>
#include <VOCGasIndexAlgorithm.h>
#include <Wire.h>
#include <SPI.h>
#include <SD.h>
#include <PacketSerial.h>
#include "AHT20.h"

#define DEBUG 0

#define VERSION "v1.0.1, MeshLink 1.00"

#define SENSECAP "\n\
   _____                      _________    ____         \n\
  / ___/___  ____  ________  / ____/   |  / __ \\       \n\
  \\__ \\/ _ \\/ __ \\/ ___/ _ \\/ /   / /| | / /_/ /   \n\
 ___/ /  __/ / / (__  )  __/ /___/ ___ |/ ____/         \n\
/____/\\___/_/ /_/____/\\___/\\____/_/  |_/_/           \n\
--------------------------------------------------------\n\
 Version: %s \n\
--------------------------------------------------------\n\
"

AHT20 AHT;
SensirionI2CSgp40 sgp40;
SensirionI2cScd4x scd4x;
VOCGasIndexAlgorithm voc_algorithm;

PacketSerial myPacketSerial;

String SDDataString = "";


//Type of transfer packet

#define PKT_TYPE_SENSOR_SCD41_CO2 0XB2
#define PKT_TYPE_SENSOR_SHT41_TEMP 0XB3
#define PKT_TYPE_SENSOR_SHT41_HUMIDITY 0XB4
#define PKT_TYPE_SENSOR_TVOC_INDEX 0XB5
#define PKT_TYPE_CMD_COLLECT_INTERVAL 0xA0
#define PKT_TYPE_CMD_BEEP_ON 0xA1   // uint32 duree en ms, puis facultatifs : uint16 frequence en Hz, uint8 rapport cyclique (127 = plus fort)
#define PKT_TYPE_CMD_BEEP_OFF 0xA2
#define PKT_TYPE_CMD_SHUTDOWN 0xA3
#define PKT_TYPE_CMD_GPS 0xA4        // chercher un recepteur GPS sur la prise Grove I2C
#define PKT_TYPE_GPS_NMEA 0xB6       // phrase NMEA GGA, texte



// sensor data send to  esp32
void sensor_data_send(uint8_t type, float data) {
  uint8_t data_buf[32] = { 0 };
  int index = 0;

  data_buf[0] = type;
  index++;

  memcpy(&data_buf[1], &data, sizeof(float));
  index += sizeof(float);

  myPacketSerial.send(data_buf, index);

#if DEBUG
  Serial.printf("---> send len:%d, data: ", index);
  for (int i = 0; i < index; i++) {
    Serial.printf("0x%x ", data_buf[i]);
  }
  Serial.println("");
#endif
}


void printUint16Hex(uint16_t value) {
  Serial.print(value < 4096 ? "0" : "");
  Serial.print(value < 256 ? "0" : "");
  Serial.print(value < 16 ? "0" : "");
  Serial.print(value, HEX);
}

void printSerialNumber(uint16_t serial0, uint16_t serial1, uint16_t serial2) {
  Serial.print("Serial: 0x");
  printUint16Hex(serial0);
  printUint16Hex(serial1);
  printUint16Hex(serial2);
  Serial.println();
}

void sensor_power_on(void) {
  pinMode(18, OUTPUT);
  digitalWrite(18, HIGH);
}

void sensor_power_off(void) {
  pinMode(18, OUTPUT);
  digitalWrite(18, LOW);
}


float temperature = 0.0;
float humidity = 0.0;

uint16_t defaultCompenstaionRh = 0x8000;
uint16_t defaultCompenstaionT = 0x6666;

uint16_t compensationRh = defaultCompenstaionRh;
uint16_t compensationT = defaultCompenstaionT;

/************************ aht  temp & humidity ****************************/

void sensor_aht_init(void) {
  AHT.begin();
}

void sensor_aht_get(void) {

  float humi, temp;

  int ret = AHT.getSensor(&humi, &temp);
  if (ret)  // GET DATA OK
  {
    Serial.print("humidity: ");
    Serial.print(humi * 100);
    Serial.print("%\t temerature: ");
    Serial.println(temp);
    temperature = temp;
    humidity = humi * 100;
    compensationT = static_cast<uint16_t>((temperature + 45) * 65535 / 175);
    compensationRh = static_cast<uint16_t>(humidity * 65535 / 100);
  } else  // GET DATA FAIL
  {
    Serial.println("GET DATA FROM AHT20 FAIL");
    compensationRh = defaultCompenstaionRh;
    compensationT = defaultCompenstaionT;
  }

  SDDataString += "aht20,";
  if (ret) {
    SDDataString += String(temperature);
    SDDataString += ',';
    SDDataString += String(humidity);
    SDDataString += ',';

    sensor_data_send(PKT_TYPE_SENSOR_SHT41_TEMP, temperature);
    sensor_data_send(PKT_TYPE_SENSOR_SHT41_HUMIDITY, humidity);
  } else {
    SDDataString += "-,-,";
  }
}

/************************ sgp40 tvoc  ****************************/

void sensor_sgp40_init(void) {
  uint16_t error;
  char errorMessage[256];

  sgp40.begin(Wire);

  uint16_t serialNumber[3];
  uint8_t serialNumberSize = 3;

  error = sgp40.getSerialNumber(serialNumber, serialNumberSize);

  if (error) {
    Serial.print("Error trying to execute getSerialNumber(): ");
    errorToString(error, errorMessage, 256);
    Serial.println(errorMessage);
  } else {
    Serial.print("SerialNumber:");
    Serial.print("0x");
    for (size_t i = 0; i < serialNumberSize; i++) {
      uint16_t value = serialNumber[i];
      Serial.print(value < 4096 ? "0" : "");
      Serial.print(value < 256 ? "0" : "");
      Serial.print(value < 16 ? "0" : "");
      Serial.print(value, HEX);
    }
    Serial.println();
  }

  uint16_t testResult;
  error = sgp40.executeSelfTest(testResult);
  if (error) {
    Serial.print("Error trying to execute executeSelfTest(): ");
    errorToString(error, errorMessage, 256);
    Serial.println(errorMessage);
  } else if (testResult != 0xD400) {
    Serial.print("executeSelfTest failed with error: ");
    Serial.println(testResult);
  }
}

void sensor_sgp40_get(void) {
  uint16_t error;
  char errorMessage[256];
  uint16_t defaultRh = 0x8000;
  uint16_t defaultT = 0x6666;
  uint16_t srawVoc = 0;

  Serial.print("sensor sgp40: ");

  error = sgp40.measureRawSignal(compensationRh, compensationT, srawVoc);
  if (error) {
    Serial.print("Error trying to execute measureRawSignal(): ");
    errorToString(error, errorMessage, 256);
    Serial.println(errorMessage);
  } else {
    Serial.print("SRAW_VOC:");
    Serial.println(srawVoc);
  }

  SDDataString += "sgp40,";
  if (error) {
    SDDataString += "-,";
  } else {
    SDDataString += String(srawVoc);
    SDDataString += ',';

    int32_t voc_index = voc_algorithm.process(srawVoc);
    Serial.print("VOC Index: ");
    Serial.println(voc_index);

    sensor_data_send(PKT_TYPE_SENSOR_TVOC_INDEX, (float)voc_index);
  }
}


/************************ scd4x  co2 ****************************/

void sensor_scd4x_init(void) {
  uint16_t error;
  char errorMessage[256];

  scd4x.begin(Wire, 0x62);

  // stop potentially previously started measurement
  error = scd4x.stopPeriodicMeasurement();
  if (error) {
    Serial.print("Error trying to execute stopPeriodicMeasurement(): ");
    errorToString(error, errorMessage, 256);
    Serial.println(errorMessage);
  }

  uint64_t serialNumber;
  error = scd4x.getSerialNumber(serialNumber);
  if (error) {
    Serial.print("Error trying to execute getSerialNumber(): ");
    errorToString(error, errorMessage, 256);
    Serial.println(errorMessage);
  } else {
    Serial.print("Serial number: ");
    Serial.println((uint32_t)(serialNumber >> 32), HEX);
    Serial.println((uint32_t)(serialNumber & 0xFFFFFFFF), HEX);
  }

  // Start Measurement
  error = scd4x.startPeriodicMeasurement();
  if (error) {
    Serial.print("Error trying to execute startPeriodicMeasurement(): ");
    errorToString(error, errorMessage, 256);
    Serial.println(errorMessage);
  }
  // scd4x.powerDown();
}

void sensor_scd4x_get(void) {
  uint16_t error;
  char errorMessage[256];

  Serial.print("sensor scd4x: ");
  // Read Measurement
  uint16_t co2;
  float temperature;
  float humidity;
  error = scd4x.readMeasurement(co2, temperature, humidity);
  if (error) {
    Serial.print("Error trying to execute readMeasurement(): ");
    errorToString(error, errorMessage, 256);
    Serial.println(errorMessage);
  } else if (co2 == 0) {
    Serial.println("Invalid sample detected, skipping.");
  } else {
    Serial.print("Co2:");
    Serial.print(co2);
    Serial.print("\t");
    Serial.print("Temperature:");
    Serial.print(temperature);
    Serial.print("\t");
    Serial.print("Humidity:");
    Serial.println(humidity);
  }

  SDDataString += "scd4x,";
  if (error) {
    SDDataString += "-,-,-,";
  } else {
    SDDataString += String(co2);
    SDDataString += ',';
    SDDataString += String(temperature);
    SDDataString += ',';
    SDDataString += String(humidity);
    SDDataString += ',';


    sensor_data_send(PKT_TYPE_SENSOR_SCD41_CO2, (float)co2);  //todo
  }
}

/************************ beep ****************************/

#define Buzzer 19  //Buzzer GPIO

void beep_init(void) {
  pinMode(Buzzer, OUTPUT);
}
void beep_off(void) {
  digitalWrite(19, LOW);
}
void beep_on(void) {
  analogWrite(Buzzer, 127);
  delay(50);
  analogWrite(Buzzer, 0);
}

// Second coeur uniquement
static bool beeping = false;
static uint32_t beep_end = 0;

void beep_stop(void) {
  analogWrite(Buzzer, 0);
  beeping = false;
}
void beep_start(const uint8_t *p, size_t n) {
  uint32_t ms = 200;
  uint16_t hz = 2700;  // resonance du buzzer MLT-8530
  uint8_t duty = 127;
  if (n >= 4) memcpy(&ms, p, 4);
  if (n >= 6) memcpy(&hz, p + 4, 2);
  if (n >= 7) duty = p[6];
  if (ms > 5000) ms = 5000;  // ne sonne jamais sans fin si l'ESP32 s'arrete
  if (hz < 100 || hz > 10000) hz = 2700;
  analogWriteFreq(hz);
  analogWrite(Buzzer, duty > 127 ? 127 : duty);
  beep_end = millis() + ms;
  beeping = true;
  Serial.printf("beep %lu ms, %u Hz, %u\r\n", (unsigned long)ms, hz, duty);
}



/************************ grove  ****************************/

void grove_adc_get(void) {
  String dataString = "";
  int adc0 = analogRead(26);
  dataString += String(adc0);
  dataString += ',';
  int adc1 = analogRead(27);
  dataString += String(adc1);
  Serial.print("grove adc: ");
  Serial.println(dataString);
}


/************************ recv cmd from esp32  ****************************/

static bool shutdown_flag = false;

static volatile bool gps_ask = false;

void onPacketReceived(const uint8_t *buffer, size_t size) {

#if DEBUG
  Serial.printf("<--- recv len:%d, data: ", size);
  for (int i = 0; i < size; i++) {
    Serial.printf("0x%x ", buffer[i]);
  }
  Serial.println("");
#endif
  if (size < 1) {
    return;
  }
  switch (buffer[0]) {
    case PKT_TYPE_CMD_SHUTDOWN:
      {
        Serial.println("cmd shutdown");
        shutdown_flag = true;
        sensor_power_off();
        break;
      }
    case PKT_TYPE_CMD_BEEP_ON:
      beep_start(buffer + 1, size - 1);
      break;
    case PKT_TYPE_CMD_BEEP_OFF:
      beep_stop();
      break;
    case PKT_TYPE_CMD_GPS:
      gps_ask = true;
      break;
    default:
      break;
  }
}

/************************ GPS (MeshLink) ****************************/

// Un GPS Grove emet du texte NMEA a 9600 bauds sur le fil jaune (broche 21), qui sert sinon d'horloge I2C aux capteurs.
// On n'ecoute que si l'ecran le demande, sans jamais rien emettre vers la prise.
static bool gps_on = false;
static uint32_t gps_last = 0;

// Phrase complete, somme de controle juste ; les positions partent vers l'ESP32
bool gps_line(char *l) {
  size_t n = strcspn(l, "\r\n");
  l[n] = 0;
  if (n < 10 || n > 90 || l[0] != '$' || l[n - 3] != '*') return false;
  uint8_t x = 0;
  for (size_t k = 1; k < n - 3; k++) x ^= l[k];
  if (strtoul(l + n - 2, nullptr, 16) != x) return false;
  if (!strncmp(l + 3, "GGA", 3)) {
    uint8_t p[96] = { PKT_TYPE_GPS_NMEA };
    memcpy(p + 1, l, n);
    myPacketSerial.send(p, n + 1);
  }
  return true;
}
struct Lines {
  char b[100];
  size_t n = 0;
  bool put(char c) {  // vrai a la fin d'une phrase juste
    if (c == '$') n = 0;
    if (n < sizeof(b) - 1) b[n++] = c;
    if (c != '\n') return false;
    b[n] = 0;
    n = 0;
    return gps_line(b);
  }
};
static Lines from_gps, from_usb;

void gps_off(void) {
  Serial2.end();
  gps_on = false;
  Wire.setSDA(20);
  Wire.setSCL(21);
  Wire.begin();
}
void gps_search(void) {
  Wire.end();
  Serial2.setTX(UART_PIN_NOT_DEFINED);
  Serial2.setRX(21);
  Serial2.setFIFOSize(512);
  Serial2.begin(9600);
  for (uint32_t t = millis(); millis() - t < 2500 && !gps_on;) {
    while (Serial2.available()) gps_on |= from_gps.put(Serial2.read());
    delay(5);
  }
  gps_last = millis();
  Serial.println(gps_on ? "GPS trouve" : "pas de GPS");
  if (!gps_on) gps_off();
}
void gps_poll(void) {
  while (Serial2.available())
    if (from_gps.put(Serial2.read())) gps_last = millis();
  if (millis() - gps_last > 60000) gps_off();  // debranche
}

/************************ setuo & loop ****************************/

int cnt = 0;
int i = 0;
bool sd_init_flag = 0;
static volatile bool ready = false;
static volatile bool usb_beep = false;

void setup() {
  Serial.begin(115200);

  Serial1.setRX(17);
  Serial1.setTX(16);
  Serial1.begin(115200);
  myPacketSerial.setStream(&Serial1);
  myPacketSerial.setPacketHandler(&onPacketReceived);

  sensor_power_on();

  Wire.setSDA(20);
  Wire.setSCL(21);
  Wire.begin();

  const int chipSelect = 13;
  SPI1.setSCK(10);
  SPI1.setTX(11);
  SPI1.setRX(12);
  if (!SD.begin(chipSelect, 1000000, SPI1)) {
    Serial.println("Card failed, or not present");
    sd_init_flag = 0;
  } else {
    Serial.println("card initialized.");
    sd_init_flag = 1;
  }

  sensor_aht_init();
  sensor_sgp40_init();
  sensor_scd4x_init();

  int32_t index_offset;
  int32_t learning_time_offset_hours;
  int32_t learning_time_gain_hours;
  int32_t gating_max_duration_minutes;
  int32_t std_initial;
  int32_t gain_factor;
  voc_algorithm.get_tuning_parameters(
    index_offset, learning_time_offset_hours, learning_time_gain_hours,
    gating_max_duration_minutes, std_initial, gain_factor);

  Serial.println("\nVOC Gas Index Algorithm parameters");
  Serial.print("Index offset:\t");
  Serial.println(index_offset);
  Serial.print("Learing time offset hours:\t");
  Serial.println(learning_time_offset_hours);
  Serial.print("Learing time gain hours:\t");
  Serial.println(learning_time_gain_hours);
  Serial.print("Gating max duration minutes:\t");
  Serial.println(gating_max_duration_minutes);
  Serial.print("Std inital:\t");
  Serial.println(std_initial);
  Serial.print("Gain factor:\t");
  Serial.println(gain_factor);


  beep_init();
  delay(500);
  beep_on();

  Serial.printf(SENSECAP, VERSION);
  ready = true;
}

// Second coeur : commandes de l'ESP32 et fin des bips
void setup1() {
  while (!ready) delay(5);
}
void loop1() {
  myPacketSerial.update();
  if (usb_beep) {
    usb_beep = false;
    const uint8_t p[4] = { 0x90, 0x01, 0, 0 };  // 400 ms
    beep_start(p, 4);
  }
  if (beeping && (int32_t)(millis() - beep_end) >= 0) beep_stop();
  delay(1);
}

void loop() {
  if (gps_ask) {
    gps_ask = false;
    if (!gps_on) gps_search();
  }
  if (gps_on) gps_poll();
  if (i > 500 && !gps_on) {
    i = 0;

    SDDataString = "";
    Serial.printf("\r\n\r\n--------- start measure %d-------\r\n", cnt);

    SDDataString += String(cnt);
    SDDataString += ',';

    cnt++;
    sensor_aht_get();
    sensor_sgp40_get();
    sensor_scd4x_get();
    grove_adc_get();

    if (sd_init_flag) {
      File dataFile = SD.open("datalog.csv", FILE_WRITE);
      // if the file is available, write to it:
      if (dataFile) {
        dataFile.println(SDDataString);
        dataFile.close();
        // print to the serial port too:
        Serial.print("sd write: ");
        Serial.println(SDDataString);
      } else {
        Serial.println("error opening datalog.txt");
      }
    }
  }

  i++;

  while (Serial.available()) {  // questions du PC : b = bip d'essai, v = version, g = chercher un GPS, phrase NMEA = GPS simule
    int c = Serial.read();
    if (c == '$' || from_usb.n) {
      if (from_usb.put(c)) Serial.println("phrase recue");
      continue;
    }
    if (c == 'b') usb_beep = true;
    if (c == 'g') gps_ask = true;
    if (c == 'v') Serial.println("version " VERSION);
  }
  delay(10);

  // while( shutdown_flag) {
  //    delay(10);
  // }
}
