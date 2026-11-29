# Kalkulator Mini — Keypad 4x4 + LCD I2C + ESP32

Hitung belanjaan di warung selalu salah karena kalkulator HP ribet? Kalkulator
kecil ini punya tombol fisik yang bisa ditekan langsung: tekan 7, tambah, 8,
sama dengan — hasilnya 15 langsung muncul di layar LCD. Empat operasi jalan
semua (tambah, kurang, kali, bagi), hasil tampil sampai dua angka di belakang
koma, dan operasi berantai juga bisa (2 + 3 + 4 langsung dijumlah berurutan).

Video penjelasan (60 detik):
https://youtube.com/shorts/Q9HAQJulyuY

## Komponen

| Bagian | Keterangan |
|---|---|
| ESP32 DevKit | Otak alat |
| Keypad membran 4x4 | 16 tombol: angka 0–9, tambah, kurang, kali, bagi, sama dengan, hapus |
| LCD 16x2 I2C (0x27) | Tampil ekspresi hitungan + hasil |
| Adaptor USB 5V 2A | Catu daya |

## Wiring

| Dari | Ke |
|---|---|
| Keypad R1 | GPIO13 |
| Keypad R2 | GPIO14 |
| Keypad R3 | GPIO27 |
| Keypad R4 | GPIO26 |
| Keypad C1 | GPIO25 |
| Keypad C2 | GPIO33 |
| Keypad C3 | GPIO32 |
| Keypad C4 | GPIO4 |
| LCD SDA | GPIO21 |
| LCD SCL | GPIO22 |
| LCD VCC | 5V (dari adaptor) |
| LCD GND | GND |
| Adaptor 5V | VIN ESP32 |
| Adaptor GND | GND |

Keypad bersifat pasif (matriks saklar) — tidak butuh catu daya, 8 pin
baris/kolomnya langsung ke GPIO ESP32.

## Pemetaan tombol

| Tombol | Fungsi |
|---|---|
| 0–9 | Angka |
| A | Tambah (+) |
| B | Kurang (−) |
| C | Kali (×) |
| D | Bagi (÷) |
| # | Sama dengan (=) |
| * | Hapus (C), mulai dari nol |

## Cara kerja

Keypad 4x4 adalah matriks 4 baris × 4 kolom. Library Keypad memindai
matriks ini: tiap baris diaktifkan bergantian dan kolom dibaca untuk tahu
tombol mana yang ditekan. Angka yang diketik disimpan sebagai teks supaya
angka 0 di depan tidak hilang, lalu diubah jadi bilangan saat operator
atau sama dengan ditekan.

Tekan operator setelah angka kedua langsung menghitung dulu (operasi
berantai): 2 + 3 + 4 dihitung sebagai (2 + 3) + 4 tanpa perlu menekan
sama dengan di tengah. Tekan angka baru setelah hasil tampil akan memulai
hitungan baru dari nol, sedangkan tekan operator setelah hasil memakai
hasil itu sebagai angka pertama. Bagi dengan nol tidak membuat alat macet:
LCD menampilkan "Error: bagi nol" dan hanya tombol hapus (*) yang diterima
sampai dihapus.

Hasil bulat tampil tanpa koma (mis. 15, bukan 15.00), hasil pecahan tampil
dengan dua angka di belakang koma (mis. 7 ÷ 2 = 3.50). Angka yang diketik
dibatasi 10 digit supaya selalu muat di LCD 16 kolom; hasil yang lebih
lebar dari 16 kolom tampil sebagai "Terlalu besar".

## Konfigurasi

Semua pengaturan ada di bagian atas sketch
`KalkulatorMiniKeypad4x4LcdI2c/KalkulatorMiniKeypad4x4LcdI2c.ino`:

| Konstanta | Nilai | Keterangan |
|---|---|---|
| `PIN_BARIS` | GPIO13, GPIO14, GPIO27, GPIO26 | Baris keypad R1–R4 |
| `PIN_KOLOM` | GPIO25, GPIO33, GPIO32, GPIO4 | Kolom keypad C1–C4 |
| `ALAMAT_LCD` | 0x27 | Alamat I2C LCD |
| `PIN_SDA_LCD` / `PIN_SCL_LCD` | GPIO21 / GPIO22 | Bus I2C LCD |
| `MAKS_DIGIT_ANGKA` | 10 | Digit terbanyak per angka |
| `JUMLAH_DESIMAL` | 2 | Angka di belakang koma pada hasil |
| `USE_TELEGRAM` | 0 (mati) | Kirim hasil ke Telegram (opsional, butuh WiFi + token bot) |

Telegram default mati: kalkulator bekerja penuh tanpa internet. Bila
diaktifkan (ubah `USE_TELEGRAM` menjadi 1 dan isi `WIFI_SSID`,
`WIFI_PASSWORD`, `BOT_TOKEN`, `CHAT_ID_TUJUAN`), tiap hasil hitungan
dikirim ke chat Telegram.

## Hasil compile (terverifikasi)

- Board: ESP32 Dev Module (ESP32 core 4.0.0)
- Arduino CLI 1.6.0, compile 29 Nov 2026
- Sketch: 326.617 byte (24% dari 1.310.720 byte)
- RAM (global): 24.904 byte (7% dari 327.680 byte)
- Library: Keypad 3.1.1, LiquidCrystal I2C 1.1.2
  (tersedia di folder `libraries/`)

## Skema

![Skema](schematic.png)

## Lisensi

MIT — lihat file `LICENSE`.
