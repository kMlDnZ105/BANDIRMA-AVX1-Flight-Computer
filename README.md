# 🛰️ BANDIRMA-AVX1 — Aviyonik Uçuş Bilgisayarı Prototipi

![Platform](https://img.shields.io/badge/Platform-ATmega328P-blue?style=flat-square)
![Sensor](https://img.shields.io/badge/IMU-MPU6050-green?style=flat-square)
![Sensor](https://img.shields.io/badge/Baro-BMP280-orange?style=flat-square)
![Storage](https://img.shields.io/badge/Log-SD%20Card%20SPI-red?style=flat-square)
![Status](https://img.shields.io/badge/Status-FLIGHT%20READY-brightgreen?style=flat-square)
![Test](https://img.shields.io/badge/Field%20Test-54.400%20Rows%20%7C%207h%2033m-blueviolet?style=flat-square)

> **Masada test edilmez. Saha seni doğrular.**  
> *Bandırma → Ankara | 07:33:19 | 54.400 satır | 1.048 m bağıl irtifa zirvesi*

---

## 📌 Projeye Genel Bakış

BANDIRMA-AVX1, sıfırdan tasarlanmış bir **aviyonik uçuş bilgisayarı prototipidir.** Temel amacı; atmosferik basınç (barometrik irtifa), 3 eksenli ivme/jiroskop (IMU) ve sıcaklık verilerini gerçek zamanlı olarak kaydetmek, kilitlenmeye karşı donanım güvencesi altında SD karta yazmak ve ardından özel geliştirilen bir yer istasyonu arayüzünde analiz etmektir.

Sistem; model roket ve insansız hava aracı (UAV) uygulamaları için temel telemetri altyapısı olmak üzere tasarlanmıştır.

---

## 🗂️ Repo Yapısı

```
📁 BANDIRMA-AVX1-Flight-Computer
 ├── 📁 src/          → Arduino (.ino) uçuş bilgisayarı gömülü yazılımı
 ├── 📁 gcs/          → index.html  — AVX1 Station Yer İstasyonu Arayüzü (JS)
 ├── 📁 data/         → LOG17.CSV   — 7.5 saatlik gerçek saha test verisi
 ├── 📁 docs/         → AVX1-GCS-RE-2026-03 Resmi Test Analiz Raporu (PDF)
 └── 📄 README.md
```

---

## ⚙️ Donanım Mimarisi

| Bileşen | Model / Değer | Görev |
|---|---|---|
| Mikrodenetleyici | ATmega328P (Arduino Nano) | Ana işlem birimi |
| Barometre / Sıcaklık | BMP280 (I²C) | İrtifa & atmosferik basınç |
| IMU (İvme + Jiro) | MPU6050 (I²C) | 3 eksenli ivme & açısal hız |
| Veri Deposu | MicroSD (SPI) | Telemetri loglama |
| Güç | Powerbank + Dummy Load Devresi | Kesintisiz güç yönetimi |
| Platform | Pertinaks PCB (el yapımı) | Kompakt montaj |

---

## 🔋 Kritik Mühendislik Çözümü: Dummy Load ile Güç Kararlılığı

Akıllı powerbank'ler, bağlı cihazdan çekilen akım eşiğin altına düştüğünde **otomatik kapanma algoritması** devreye sokar. ATmega328P tabanlı sistemimizin uyku modlarındaki düşük tüketimi bu kapanmayı tetikleyerek veri kaybına yol açıyordu.

### Çözüm: Paralel Isıl Yük Devresi

İki adet **220 Ω direnç**, powerbank çıkışına paralel bağlanarak devamlı bir "sözde yük" oluşturulmuştur:

```
Powerbank (+) ──┬── [220Ω R1] ──┐
                └── [220Ω R2] ──┴── GND
```

**Hesaplama:**

```
P_toplam = V² / R_paralel

R_paralel = (220 × 220) / (220 + 220) = 110 Ω

P = (5V)² / 110Ω ≈ 0.23 W  →  Isıl yönetim eşiğin altında, güvenli
```

Bu tasarım sayesinde powerbank her zaman "cihazın çalıştığını" algılar ve **kapanma algoritması hiçbir zaman tetiklenmez.**

**Sonuç:** 7 saat 33 dakika 19 saniye boyunca tek bir veri kesintisi yaşanmadan 54.400 satır telemetri kaydedilmiştir.

---

## 💾 Gömülü Yazılım: Kilitlenme Koruma Protokolü

```cpp
// Watchdog Timer — sistem kilitlenmesine karşı donanım güvencesi
wdt_enable(WDTO_8S);   // 8 saniyede yanıt alınamazsa → donanım reset

// Her döngüde WDT sıfırla
wdt_reset();

// SD kart tamponu düzenli boşalt — güç kesintisinde veri kaybı önlenir
logFile.flush();
```

Loglama mimarisi:
- **Append modu:** Cihaz her yeniden başladığında mevcut dosyaya ekleme yapar; veri asla üzerine yazılmaz.
- **500 ms örnekleme:** BMP280 + MPU6050 eş zamanlı okunur, tek satır olarak SD'ye yazılır.
- **CSV şeması:** `timestamp, altitude, rel_altitude, temperature, pressure, ax, ay, az, gx, gy, gz, g_force, tilt_angle`

---

## 🖥️ AVX1 Station — Yer İstasyonu Arayüzü

`gcs/index.html` dosyası; tek başına çalışan, sunucu gerektirmeyen bir **JavaScript telemetri analiz istasyonudur.**

**Özellikler:**
- 📊 **Dashboard:** Maks/Min/Ort irtifa, basınç, sıcaklık, G-kuvveti, tilt metrikleri
- 📈 **Grafikler:** İrtifa–basınç profili, G-kuvveti ve eğim açısı zaman serisi
- 🚨 **Olay Günlüğü:** `HIGH_G`, `BRAKE`, `DESCENT`, `TEMPDROP`, `VIRAJ` otomatik tespiti
- 📄 **Rapor:** PDF çıktısı (jsPDF entegrasyonu)

**Nasıl kullanılır:**
1. `gcs/index.html` dosyasını tarayıcıda aç
2. `data/LOG17.CSV` dosyasını yükle
3. Tüm analiz otomatik olarak çalışır

---

## 📊 Saha Testi Sonuçları — LOG17.CSV

**Test Güzergahı:** Bandırma Otogarı → Ankara AŞTİ  
**Test Tarihi:** Mayıs 2026  
**Toplam Süre:** 07:33:19  
**Örnekleme Periyodu:** 500 ms  

| Metrik | Değer |
|---|---|
| Toplam Kayıt | 54.400 satır |
| Maks. İrtifa (MSL) | 1.057,19 m |
| Maks. Bağıl İrtifa | 1.048,28 m |
| Min. Basınç | 892,55 hPa |
| Maks. G-Kuvveti | 1,432 g |
| Maks. Eğim Açısı | 73,60° |
| Tespit Edilen Kritik Olay | 18 × VIRAJ |
| Yazma Hatası | **0** |
| Güç Kesintisi | **0** |

Barometrik irtifa verisi, **ISA (Uluslararası Standart Atmosfer)** modeliyle ±15 m hata payı içinde doğrulanmıştır.

---

## 📄 Detaylı Analiz Raporu

Tam post-test analizi için `docs/` klasöründeki resmi rapora bakınız:  
**AVX1-GCS-RE-2026-03 — Detaylı Misyon, Telemetri ve Post-Test Analiz Raporu**

---

## 🛠️ Kullanılan Teknolojiler

`C++ / Arduino` &nbsp;|&nbsp; `JavaScript (Vanilla)` &nbsp;|&nbsp; `Chart.js` &nbsp;|&nbsp; `jsPDF` &nbsp;|&nbsp; `BMP280` &nbsp;|&nbsp; `MPU6050` &nbsp;|&nbsp; `SPI` &nbsp;|&nbsp; `I²C`

---

## 👤 Geliştirici

**Kemal Deniz Civelek**  
Aviyonik Sistem Tasarımcısı — BANDIRMA-AVX1 Projesi  

---

*Rapor Kodu: AVX1-GCS-RE-2026-03 | Rev. A*
