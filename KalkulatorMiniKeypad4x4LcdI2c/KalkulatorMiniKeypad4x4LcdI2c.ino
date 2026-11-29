// ============================================================
//  Kalkulator Mini — Keypad 4x4 + LCD I2C 16x2 + ESP32
// ------------------------------------------------------------
//  Kalkulator fisik dengan tombol sungguhan: tekan angka dan
//  operator di keypad, hasilnya langsung tampil di LCD.
//  Mendukung tambah, kurang, kali, dan bagi, plus operasi
//  berantai (hasil sebelumnya jadi angka pertama berikutnya).
//
//  Pemetaan tombol keypad 4x4 (tata letak standar):
//    1  2  3  A(+)      A = tambah     * = hapus (C)
//    4  5  6  B(-)      B = kurang     # = sama dengan (=)
//    7  8  9  C(*)      C = kali
//    *  0  #  D(/)      D = bagi
//
//  Library yang dibutuhkan (Arduino Library Manager):
//    - Keypad by Mark Stanley, v3.1.1
//    - LiquidCrystal I2C by Frank de Brabander, v1.1.2
//    - UniversalTelegramBot v1.3.0 + ArduinoJson v6.21.5
//      (hanya bila USE_TELEGRAM diaktifkan di bawah)
// ============================================================

#include <Keypad.h>
#include <LiquidCrystal_I2C.h>
#include <Wire.h>

// ---------------- KONFIGURASI ----------------

// Keypad 4x4: 4 pin baris + 4 pin kolom ke ESP32.
// Keypad bersifat pasif (matriks saklar) — tidak butuh catu daya.
const uint8_t JUMLAH_BARIS = 4;
const uint8_t JUMLAH_KOLOM = 4;
const uint8_t PIN_BARIS[JUMLAH_BARIS] = {13, 14, 27, 26};  // R1..R4
const uint8_t PIN_KOLOM[JUMLAH_KOLOM] = {25, 33, 32, 4};   // C1..C4

// Tata letak tombol keypad (baris x kolom).
const char PETA_TOMBOL[JUMLAH_BARIS][JUMLAH_KOLOM] = {
  {'1', '2', '3', 'A'},
  {'4', '5', '6', 'B'},
  {'7', '8', '9', 'C'},
  {'*', '0', '#', 'D'}
};

// Operator yang dipakai tombol A/B/C/D.
const char OPERATOR_TAMBAH = 'A';  // tombol A = +
const char OPERATOR_KURANG = 'B';  // tombol B = -
const char OPERATOR_KALI   = 'C';  // tombol C = x
const char OPERATOR_BAGI   = 'D';  // tombol D = /

// Tombol fungsi khusus.
const char TOMBOL_HAPUS = '*';  // hapus semua, mulai dari nol
const char TOMBOL_SAMA_DENGAN = '#';

// LCD I2C 16x2: SDA -> GPIO21, SCL -> GPIO22 (pin I2C bawaan ESP32).
const uint8_t ALAMAT_LCD = 0x27;
const uint8_t LEBAR_LCD = 16;
const uint8_t TINGGI_LCD = 2;
const uint8_t PIN_SDA_LCD = 21;
const uint8_t PIN_SCL_LCD = 22;

// Batas input dan tampilan.
const uint8_t MAKS_DIGIT_ANGKA = 10;   // digit terbanyak per angka
const uint8_t JUMLAH_DESIMAL = 2;      // angka di belakang koma pada hasil
const unsigned long JEDA_DEBOUNCE_MS = 50;  // jeda antar baca tombol (Keypad sudah debounce internal, ini pengaman ganda)

// Telegram (OPSIONAL, default MATI): kalkulator ini bekerja penuh tanpa
// internet. Aktifkan hanya bila hasil hitungan ingin dikirim ke chat
// Telegram — isi WIFI_SSID, WIFI_PASSWORD, dan BOT_TOKEN di bawah.
#define USE_TELEGRAM 0
#if USE_TELEGRAM
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <UniversalTelegramBot.h>
#include <ArduinoJson.h>
const char* WIFI_SSID = "NAMA_WIFI_ANDA";
const char* WIFI_PASSWORD = "PASSWORD_WIFI_ANDA";
const char* BOT_TOKEN = "TOKEN_BOT_TELEGRAM_ANDA";
const char* CHAT_ID_TUJUAN = "CHAT_ID_TUJUAN_ANDA";
WiFiClientSecure klienTelegram;
UniversalTelegramBot botTelegram(BOT_TOKEN, klienTelegram);
#endif

// ---------------- OBJEK PERANGKAT ----------------

Keypad keypad = Keypad(makeKeymap(PETA_TOMBOL), (uint8_t*)PIN_BARIS,
                       (uint8_t*)PIN_KOLOM, JUMLAH_BARIS, JUMLAH_KOLOM);
LiquidCrystal_I2C lcd(ALAMAT_LCD, LEBAR_LCD, TINGGI_LCD);

// ---------------- STATE KALKULATOR ----------------

// Angka yang sedang diketik (teks, supaya angka 0 di depan tidak hilang).
String angkaMasuk = "";
// Angka pertama dan kedua sebagai bilangan.
float angkaPertama = 0;
float angkaKedua = 0;
// Operator yang dipilih ('A'..'D'), atau '\0' bila belum ada.
char operatorTerpilih = '\0';
// Benar bila layar sedang menampilkan hasil (tekanan angka berikutnya
// memulai hitungan baru, tekanan operator memakai hasil sebagai angka pertama).
bool sedangMenampilkanHasil = false;
// Benar bila terjadi kesalahan (mis. bagi nol) sampai tombol hapus ditekan.
bool terjadiKesalahan = false;

// ---------------- FUNGSI BANTU ----------------

// Mengubah operator internal (A/B/C/D) menjadi simbol tampil (+ - x /).
char simbolOperator(char operatorInternal) {
  switch (operatorInternal) {
    case OPERATOR_TAMBAH: return '+';
    case OPERATOR_KURANG: return '-';
    case OPERATOR_KALI:   return 'x';
    case OPERATOR_BAGI:   return '/';
    default:              return ' ';
  }
}

// Memformat hasil: bilangan bulat tampil tanpa koma, sisanya 2 desimal.
// Hasil yang terlalu besar untuk LCD 16 kolom tampil sebagai "Terlalu besar".
String formatHasil(float hasil) {
  if (isnan(hasil) || isinf(hasil)) {
    return "Error";
  }
  String teks;
  if (hasil == (long)hasil && fabs(hasil) < 1000000000L) {
    teks = String((long)hasil);
  } else {
    teks = String(hasil, (unsigned int)JUMLAH_DESIMAL);
  }
  if (teks.length() > LEBAR_LCD) {
    return "Terlalu besar";
  }
  return teks;
}

// Menulis ulang kedua baris LCD dari state saat ini.
// Baris 0: ekspresi (mis. "7+8"), baris 1: angka yang diketik / hasil.
void tampilkanLayar() {
  lcd.clear();
  lcd.setCursor(0, 0);
  if (terjadiKesalahan) {
    lcd.print("Error: bagi nol");
    lcd.setCursor(0, 1);
    lcd.print("Tekan * hapus");
    return;
  }
  // Baris 0: angka pertama + operator + angka kedua (bila sudah ada).
  String ekspresi = "";
  if (sedangMenampilkanHasil || operatorTerpilih != '\0') {
    ekspresi += formatHasil(angkaPertama);
    if (operatorTerpilih != '\0') {
      ekspresi += simbolOperator(operatorTerpilih);
    }
  }
  if (operatorTerpilih != '\0' && !sedangMenampilkanHasil) {
    ekspresi += angkaMasuk;
  }
  if (ekspresi.length() > 0) {
    lcd.print(ekspresi.substring(0, LEBAR_LCD));
  }
  // Baris 1: angka yang sedang diketik, atau hasil bila baru dihitung.
  lcd.setCursor(0, 1);
  if (sedangMenampilkanHasil) {
    lcd.print(formatHasil(angkaPertama));
  } else if (angkaMasuk.length() > 0) {
    lcd.print(angkaMasuk);
  } else if (operatorTerpilih == '\0') {
    lcd.print("0");
  }
}

// Menghapus semua state dan kembali ke layar awal.
void hapusSemua() {
  angkaMasuk = "";
  angkaPertama = 0;
  angkaKedua = 0;
  operatorTerpilih = '\0';
  sedangMenampilkanHasil = false;
  terjadiKesalahan = false;
  tampilkanLayar();
}

// Menghitung angkaPertama (operator) angkaKedua.
// Mengembalikan false bila pembagian dengan nol.
bool hitung() {
  if (operatorTerpilih == '\0') {
    return true;
  }
  angkaKedua = angkaMasuk.toFloat();
  switch (operatorTerpilih) {
    case OPERATOR_TAMBAH:
      angkaPertama = angkaPertama + angkaKedua;
      break;
    case OPERATOR_KURANG:
      angkaPertama = angkaPertama - angkaKedua;
      break;
    case OPERATOR_KALI:
      angkaPertama = angkaPertama * angkaKedua;
      break;
    case OPERATOR_BAGI:
      if (angkaKedua == 0) {
        terjadiKesalahan = true;
        return false;
      }
      angkaPertama = angkaPertama / angkaKedua;
      break;
  }
  return true;
}

#if USE_TELEGRAM
// Mengirim hasil hitungan ke chat Telegram (hanya bila USE_TELEGRAM = 1).
void kirimHasilTelegram(const String& ekspresi, const String& hasil) {
  if (WiFi.status() != WL_CONNECTED) {
    return;
  }
  String pesan = "Kalkulator: " + ekspresi + " = " + hasil;
  botTelegram.sendMessage(CHAT_ID_TUJUAN, pesan, "");
}
#endif

// Memproses satu tombol yang ditekan.
void prosesTombol(char tombol) {
  Serial.print("Tombol: ");
  Serial.println(tombol);

  // Saat error, hanya tombol hapus yang diterima.
  if (terjadiKesalahan) {
    if (tombol == TOMBOL_HAPUS) {
      hapusSemua();
    }
    return;
  }

  // Tombol hapus: mulai dari nol.
  if (tombol == TOMBOL_HAPUS) {
    hapusSemua();
    return;
  }

  // Tombol sama dengan: hitung dan tampilkan hasil.
  if (tombol == TOMBOL_SAMA_DENGAN) {
    if (operatorTerpilih == '\0' || angkaMasuk.length() == 0) {
      return;  // belum ada yang bisa dihitung
    }
    String ekspresi = formatHasil(angkaPertama);
    ekspresi += simbolOperator(operatorTerpilih);
    ekspresi += angkaMasuk;
    if (hitung()) {
      sedangMenampilkanHasil = true;
      angkaMasuk = "";
      operatorTerpilih = '\0';
#if USE_TELEGRAM
      kirimHasilTelegram(ekspresi, formatHasil(angkaPertama));
#endif
    }
    tampilkanLayar();
    return;
  }

  // Tombol operator (A/B/C/D): simpan angka pertama, lanjut ke angka kedua.
  // Bila operator ditekan dua kali beruntun, operator terakhir yang dipakai.
  // Bila sudah ada hasil, hasil itu jadi angka pertama hitungan berikutnya.
  if (tombol == OPERATOR_TAMBAH || tombol == OPERATOR_KURANG ||
      tombol == OPERATOR_KALI || tombol == OPERATOR_BAGI) {
    if (sedangMenampilkanHasil) {
      sedangMenampilkanHasil = false;
      angkaMasuk = "";
    } else if (angkaMasuk.length() > 0) {
      if (operatorTerpilih != '\0') {
        // Operasi berantai: hitung dulu (mis. 2+3+ lalu 4 = 9).
        if (!hitung()) {
          tampilkanLayar();
          return;
        }
      } else {
        angkaPertama = angkaMasuk.toFloat();
      }
      angkaMasuk = "";
    } else if (operatorTerpilih == '\0' && angkaPertama == 0) {
      return;  // operator tanpa angka pertama diabaikan
    }
    operatorTerpilih = tombol;
    tampilkanLayar();
    return;
  }

  // Tombol angka 0-9: tambah ke angka yang sedang diketik.
  if (tombol >= '0' && tombol <= '9') {
    if (sedangMenampilkanHasil) {
      // Angka baru setelah hasil = hitungan baru dari nol.
      hapusSemua();
    }
    if (angkaMasuk.length() >= MAKS_DIGIT_ANGKA) {
      return;  // digit sudah penuh, abaikan
    }
    // Cegah angka "00", "000" di depan (tetap izinkan "0" tunggal).
    if (angkaMasuk == "0") {
      angkaMasuk = String(tombol);
    } else {
      angkaMasuk += tombol;
    }
    tampilkanLayar();
    return;
  }
}

// ---------------- SETUP & LOOP ----------------

void setup() {
  Serial.begin(115200);
  Serial.println("Kalkulator Mini keypad 4x4 + LCD I2C mulai.");

  Wire.begin(PIN_SDA_LCD, PIN_SCL_LCD);
  lcd.init();
  lcd.backlight();
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("Kalkulator Mini");
  lcd.setCursor(0, 1);
  lcd.print("Tekan tombol...");
  delay(1500);
  hapusSemua();

#if USE_TELEGRAM
  klienTelegram.setInsecure();
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  Serial.print("Menghubungkan WiFi");
  unsigned long mulai = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - mulai < 15000) {
    delay(500);
    Serial.print(".");
  }
  Serial.println(WiFi.status() == WL_CONNECTED ? " terhubung." : " gagal.");
#endif
}

void loop() {
  char tombol = keypad.getKey();
  if (tombol != NO_KEY) {
    prosesTombol(tombol);
    delay(JEDA_DEBOUNCE_MS);
  }
}
