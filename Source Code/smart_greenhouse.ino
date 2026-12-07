// ==================== 1. LIBRARY ====================
#include <Arduino.h>
#include <DHT.h>
#include <WiFi.h>
#include <PubSubClient.h>

// ==================== 2. PIN ====================
#define DHTPIN  4
#define DHTTYPE DHT22

const int trigPin = 5;
const int echoPin = 18;

const int soilPin = 34;
const int ldrPin  = 35;

const int fanPin   = 25;
const int pompaPin = 27;   // RELAY untuk pompa
const int ledPin   = 2;

// ==================== 3. WIFI & MQTT ====================
const char* ssid     = "PunyaMalik";
const char* password = "cihuyawok";

// --- Broker MQTT ---
const char* MQTT_HOST = "broker.hivemq.com";   // ganti dengan host/IP broker
const uint16_t MQTT_PORT = 1883;               // port TCP (bukan port WebSocket)
const char* MQTT_USER = "";                    // kosongkan jika tanpa autentikasi
const char* MQTT_PASS = "";
const char* MQTT_CLIENT_ID = "smart-greenhouse-esp32-01";   // harus unik per perangkat

// --- Topik ---
const char* TOPIC_DATA   = "greenhouse/data";     // data sensor + aktuator (JSON)
const char* TOPIC_STATUS = "greenhouse/status";   // online / offline

// ==================== 4. PENGATURAN OUTPUT ====================
// true  = HIGH menyalakan modul.
// false = LOW menyalakan modul (banyak modul relay 5V begini).
const bool FAN_ACTIVE_HIGH   = true;
const bool POMPA_ACTIVE_HIGH = true;

// ==================== 5. THRESHOLD ====================
// Kipas: ON jika suhu > BATAS_SUHU, OFF jika <= BATAS_SUHU - HIST_SUHU.
const float BATAS_SUHU = 20.0f;
const float HIST_SUHU  = 0.5f;

// LED: ON jika kecerahan <= 45%, OFF jika >= 46%.
const int BATAS_CAHAYA_LED = 45;

// Pompa: ON jika tanah < 30%, OFF jika tanah >= 50%.
const int BATAS_TANAH_KERING = 30;
const int BATAS_TANAH_BASAH  = 50;

// Pengaman pompa.
const unsigned long MAKS_POMPA_ON = 10000;   // maks menyala 10 detik
const unsigned long JEDA_POMPA    = 60000;   // istirahat 60 detik

const float BATAS_JARAK  = 10.0f;
const float OFFSET_JARAK = 0.0f;

// ==================== 6. KALIBRASI SENSOR ====================
// Isi dari nilai "Soil raw" di Serial Monitor.
// SOIL_KERING = raw saat kering, SOIL_BASAH = raw saat basah.
const int SOIL_KERING = 3777;   // raw saat kering (hasil ukur)
const int SOIL_BASAH  = 3396;   // raw saat basah (hasil ukur)

// Perkiraan LDR. Sesuaikan jika arah/nilai raw berbeda.
const int LDR_GELAP  = 4095;
const int LDR_TERANG = 200;

// ==================== 7. INTERVAL ====================
const unsigned long INTERVAL_JARAK  = 200;     // 5x/detik
const unsigned long INTERVAL_DHT    = 2500;    // DHT22 maksimal ~0,5x/detik
const unsigned long INTERVAL_SENSOR = 200;     // soil, LDR, kontrol aktuator
const unsigned long INTERVAL_CETAK  = 2500;    // Serial Monitor
const unsigned long INTERVAL_UPLOAD = 200;     // 200 = 5 data/detik, 333 = 3 data/detik
const unsigned long INTERVAL_WIFI   = 15000;
const unsigned long INTERVAL_MQTT   = 5000;    // jeda percobaan konek ulang broker

unsigned long waktuJarak  = 0;
unsigned long waktuDHT    = 0;
unsigned long waktuSensor = 0;
unsigned long waktuCetak  = 0;
unsigned long waktuUpload = 0;
unsigned long waktuWiFi   = 0;
unsigned long waktuMQTT   = 0;

unsigned long mulaiPompa   = 0;
unsigned long selesaiPompa = 0;

// ==================== 8. OBJEK & DATA ====================
DHT dht(DHTPIN, DHTTYPE);
WiFiClient client;
PubSubClient mqtt(client);

float suhu  = NAN;
float hum   = NAN;
float jarak = -1.0f;

int soilRaw      = 0;
int soilPersen   = -1;
int ldrRaw       = 0;
int cahayaPersen = -1;

bool fanOn     = false;
bool pompaOn   = false;
bool jedaPompa = false;
bool ledOn     = false;

// ==================== 9. OUTPUT AKTUATOR ====================
void tulisOutput(int pin, bool on, bool activeHigh) {
  bool levelHigh = activeHigh ? on : !on;
  digitalWrite(pin, levelHigh ? HIGH : LOW);
}

void terapkanOutput() {
  tulisOutput(fanPin, fanOn, FAN_ACTIVE_HIGH);
  tulisOutput(pompaPin, pompaOn, POMPA_ACTIVE_HIGH);
  digitalWrite(ledPin, ledOn ? HIGH : LOW);
}

// ==================== 10. PEMBACAAN ADC ====================
int bacaADC(int pin) {
  const int jumlahSampel = 20;
  uint32_t total = 0;

  analogRead(pin);   // buang pembacaan pertama

  for (int i = 0; i < jumlahSampel; i++) {
    total += analogRead(pin);
    delay(1);
  }

  return total / jumlahSampel;
}

int hitungPersen(int raw, int nilaiNol, int nilaiSeratus) {
  if (nilaiNol == nilaiSeratus) {
    return -1;
  }

  float persen = 100.0f * (raw - nilaiNol) /
                 (nilaiSeratus - nilaiNol);

  persen = constrain(persen, 0.0f, 100.0f);

  return (int)roundf(persen);
}

const char* statusTanah(int persen) {
  if (persen < 0)  return "Tidak valid";
  if (persen < 30) return "Kering";
  if (persen < 70) return "Lembap";
  return "Basah";
}

const char* statusCahaya(int persen) {
  if (persen < 0)  return "Tidak valid";
  if (persen < 30) return "Gelap";
  if (persen < 70) return "Redup";
  return "Terang";
}

// ==================== 11. PEMBACAAN HC-SR04 ====================
float bacaJarak() {
  digitalWrite(trigPin, LOW);
  delayMicroseconds(2);

  digitalWrite(trigPin, HIGH);
  delayMicroseconds(10);
  digitalWrite(trigPin, LOW);

  unsigned long durasi = pulseIn(echoPin, HIGH, 30000UL);

  if (durasi == 0) {
    return -1.0f;
  }

  float hasil = durasi * 0.0343f / 2.0f + OFFSET_JARAK;

  if (hasil < 2.0f || hasil > 400.0f) {
    return -1.0f;
  }

  return hasil;
}

// ==================== 12. KONTROL AKTUATOR (OTOMATIS DARI SENSOR) ====================
void updateKontrol() {
  // ---- Kipas: berdasarkan suhu DHT22 ----
  if (isnan(suhu)) {
    fanOn = false;                          // sensor gagal = mati
  } else if (suhu > BATAS_SUHU) {
    fanOn = true;
  } else if (suhu <= BATAS_SUHU - HIST_SUHU) {
    fanOn = false;
  }

  // ---- LED: berdasarkan kecerahan LDR ----
  if (cahayaPersen < 0) {
    ledOn = false;                                // data LDR tidak valid = mati
  } else {
    ledOn = (cahayaPersen <= BATAS_CAHAYA_LED);   // <=45% nyala, >=46% mati
  }

  // ---- Pompa: berdasarkan kelembapan tanah ----
  if (soilPersen < 0) {
    pompaOn = false;                        // data soil tidak valid = mati
  } else if (pompaOn) {
    if (soilPersen >= BATAS_TANAH_BASAH) {
      pompaOn = false;                      // tanah sudah cukup basah
    } else if (millis() - mulaiPompa >= MAKS_POMPA_ON) {
      pompaOn = false;                      // batas waktu pengaman
      jedaPompa = true;
      selesaiPompa = millis();
      Serial.println("Pompa: batas waktu tercapai, istirahat dulu.");
    }
  } else {
    if (jedaPompa && millis() - selesaiPompa < JEDA_POMPA) {
      // masih istirahat
    } else {
      jedaPompa = false;

      if (soilPersen < BATAS_TANAH_KERING) {
        pompaOn = true;
        mulaiPompa = millis();
      }
    }
  }

  terapkanOutput();
}

// ==================== 13. CETAK DATA ====================
void cetakData() {
  Serial.println("\n--------------------------------");

  Serial.printf(
    "WiFi       : %s\n",
    WiFi.status() == WL_CONNECTED ? "Terhubung" : "Terputus"
  );
  Serial.printf(
    "MQTT       : %s\n",
    mqtt.connected() ? "Terhubung" : "Terputus"
  );

  Serial.println();

  if (isnan(suhu) || isnan(hum)) {
    Serial.println("DHT22      : Gagal membaca sensor");
  } else {
    Serial.printf("Suhu       : %.1f C\n", suhu);
    Serial.printf("Kelembapan : %.1f %%\n", hum);
  }

  Serial.printf("Soil raw   : %d\n", soilRaw);
  Serial.printf("Tanah      : %d %% (%s)\n", soilPersen, statusTanah(soilPersen));

  Serial.printf("LDR raw    : %d\n", ldrRaw);
  Serial.printf("Cahaya     : %d %% perkiraan (%s)\n",
                cahayaPersen, statusCahaya(cahayaPersen));

  if (jarak < 0) {
    Serial.println("Jarak      : Tidak valid/tidak terdeteksi");
  } else {
    Serial.printf("Jarak      : %.2f cm\n", jarak);

    if (jarak > BATAS_JARAK) {
      Serial.println("PERINGATAN: Jarak lebih dari 10 cm!");
    }
  }

  Serial.printf("Kipas      : %s\n", fanOn ? "ON" : "OFF");

  if (pompaOn) {
    unsigned long berjalan = millis() - mulaiPompa;
    unsigned long sisa = (berjalan < MAKS_POMPA_ON)
                           ? (MAKS_POMPA_ON - berjalan) / 1000
                           : 0;
    Serial.printf("Pompa      : ON (maks %lu dtk lagi)\n", sisa);
  } else if (jedaPompa && millis() - selesaiPompa < JEDA_POMPA) {
    unsigned long sisa = (JEDA_POMPA - (millis() - selesaiPompa)) / 1000;
    Serial.printf("Pompa      : OFF (istirahat %lu dtk lagi)\n", sisa);
  } else {
    Serial.println("Pompa      : OFF");
  }

  Serial.printf("LED        : %s\n", ledOn ? "ON" : "OFF");
}

// ==================== 14. WIFI ====================
void updateWiFi() {
  if (WiFi.status() == WL_CONNECTED) {
    return;
  }

  if (millis() - waktuWiFi >= INTERVAL_WIFI) {
    waktuWiFi = millis();

    Serial.println("Mencoba menyambungkan ulang WiFi...");
    WiFi.reconnect();
  }
}

// ==================== 15. MQTT ====================
// Koneksi ke broker, non-blocking: satu percobaan tiap INTERVAL_MQTT.
void updateMQTT() {
  if (WiFi.status() != WL_CONNECTED) {
    return;
  }

  if (mqtt.connected()) {
    mqtt.loop();
    return;
  }

  if (millis() - waktuMQTT < INTERVAL_MQTT) {
    return;
  }
  waktuMQTT = millis();

  Serial.println("Mencoba menyambung ke broker MQTT...");

  // Last Will: broker mengirim "offline" otomatis jika ESP32 putus.
  bool ok;
  if (strlen(MQTT_USER) > 0) {
    ok = mqtt.connect(MQTT_CLIENT_ID, MQTT_USER, MQTT_PASS,
                      TOPIC_STATUS, 1, true, "offline");
  } else {
    ok = mqtt.connect(MQTT_CLIENT_ID, nullptr, nullptr,
                      TOPIC_STATUS, 1, true, "offline");
  }

  if (ok) {
    Serial.println("MQTT: terhubung ke broker.");
    mqtt.publish(TOPIC_STATUS, "online", true);
  } else {
    Serial.printf("MQTT: gagal, rc=%d\n", mqtt.state());
  }
}

// Publish senyap (tanpa print tiap kirim) karena frekuensinya tinggi.
void kirimMQTT() {
  if (!mqtt.connected()) {
    return;
  }

  // Data tidak valid dikirim sebagai null.
  char suhuStr[12], humStr[12], jarakStr[12], soilStr[12], cahayaStr[12];

  if (isnan(suhu)) strcpy(suhuStr, "null");
  else snprintf(suhuStr, sizeof(suhuStr), "%.1f", suhu);

  if (isnan(hum)) strcpy(humStr, "null");
  else snprintf(humStr, sizeof(humStr), "%.1f", hum);

  if (jarak < 0) strcpy(jarakStr, "null");
  else snprintf(jarakStr, sizeof(jarakStr), "%.2f", jarak);

  if (soilPersen < 0) strcpy(soilStr, "null");
  else snprintf(soilStr, sizeof(soilStr), "%d", soilPersen);

  if (cahayaPersen < 0) strcpy(cahayaStr, "null");
  else snprintf(cahayaStr, sizeof(cahayaStr), "%d", cahayaPersen);

  char payload[256];
  snprintf(payload, sizeof(payload),
           "{\"suhu\":%s,\"kelembapan\":%s,\"tanah\":%s,\"cahaya\":%s,"
           "\"jarak\":%s,\"kipas\":%d,\"pompa\":%d,\"led\":%d}",
           suhuStr, humStr, soilStr, cahayaStr, jarakStr,
           fanOn ? 1 : 0, pompaOn ? 1 : 0, ledOn ? 1 : 0);

  mqtt.publish(TOPIC_DATA, payload);
}

// ==================== 16. SETUP ====================
void setup() {
  Serial.begin(115200);
  delay(500);

  Serial.println("\n================================");
  Serial.println("        SMART GREEN HOUSE");
  Serial.println("================================");

  // Siapkan level OFF sebelum mengaktifkan output.
  tulisOutput(fanPin, false, FAN_ACTIVE_HIGH);
  tulisOutput(pompaPin, false, POMPA_ACTIVE_HIGH);
  digitalWrite(ledPin, LOW);

  pinMode(fanPin, OUTPUT);
  pinMode(pompaPin, OUTPUT);
  pinMode(ledPin, OUTPUT);

  terapkanOutput();

  // HC-SR04.
  pinMode(trigPin, OUTPUT);
  pinMode(echoPin, INPUT);
  digitalWrite(trigPin, LOW);

  // Sensor analog.
  pinMode(soilPin, INPUT);
  pinMode(ldrPin, INPUT);

  analogReadResolution(12);
  analogSetPinAttenuation(soilPin, ADC_11db);
  analogSetPinAttenuation(ldrPin, ADC_11db);

  // DHT22.
  dht.begin();

  // WiFi dimulai tanpa menunggu koneksi.
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(ssid, password);

  waktuWiFi = millis();

  // MQTT.
  mqtt.setServer(MQTT_HOST, MQTT_PORT);
  mqtt.setBufferSize(512);

  Serial.printf("Kipas ON jika suhu > %.1f C\n", BATAS_SUHU);
  Serial.printf("LED ON jika cahaya <= %d %%\n", BATAS_CAHAYA_LED);
  Serial.printf("Pompa ON jika tanah < %d %%\n", BATAS_TANAH_KERING);
}

// ==================== 17. LOOP ====================
void loop() {
  // Pembacaan jarak (cepat).
  if (millis() - waktuJarak >= INTERVAL_JARAK) {
    waktuJarak = millis();
    jarak = bacaJarak();
  }

  // DHT22 (lambat).
  if (millis() - waktuDHT >= INTERVAL_DHT) {
    waktuDHT = millis();

    suhu = dht.readTemperature();
    hum  = dht.readHumidity();

    if (isnan(suhu) || isnan(hum)) {
      suhu = NAN;
      hum  = NAN;
    }
  }

  // Soil, LDR, dan kontrol aktuator (cepat).
  if (millis() - waktuSensor >= INTERVAL_SENSOR) {
    waktuSensor = millis();

    soilRaw = bacaADC(soilPin);
    soilPersen = hitungPersen(soilRaw, SOIL_KERING, SOIL_BASAH);

    ldrRaw = bacaADC(ldrPin);
    cahayaPersen = hitungPersen(ldrRaw, LDR_GELAP, LDR_TERANG);

    updateKontrol();
  }

  // Serial Monitor (tetap lambat supaya tidak penuh).
  if (millis() - waktuCetak >= INTERVAL_CETAK) {
    waktuCetak = millis();
    cetakData();
  }

  updateWiFi();
  updateMQTT();

  if (millis() - waktuUpload >= INTERVAL_UPLOAD) {
    waktuUpload = millis();
    kirimMQTT();
  }
}
