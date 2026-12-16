# PawFeed

ESP32 tabanlı, mobil kontrollü akıllı evcil hayvan besleme istasyonu. Mamayı tartarak verir, hayvan kaba yaklaşınca fotoğrafını çekip Telegram'dan gönderir.

Sakarya Üniversitesi, BSM 313 Nesnelerin İnterneti ve Uygulamaları dersi projesi (2026).

<p>
  <img src="docs-report/images/pawfeed.jpg" alt="PawFeed prototipi" height="420">
  <img src="docs-report/images/blynk.jpg" alt="Blynk mobil arayüzü" height="420">
</p>

## Özellikler

- **Uzaktan besleme:** Blynk uygulamasında porsiyon gram olarak seçilir, BESLE düğmesiyle dökülür.
- **Zamanlanmış besleme:** Kaydedilen saatte günde bir öğün verilir. Ayarlar elektrik kesilince silinmez.
- **Tartarak porsiyonlama:** Motor, kabın altındaki yük hücresi porsiyona ulaşıldığını ölçünce durur.
- **Sıkışma giderme:** Mama akışı kesilirse burgu kısa süre geri döner ve yavaş hızda yeniden dener.
- **Ziyaret fotoğrafı:** Hayvan 25 cm'den yakına gelince fotoğraf Telegram'a gönderilir, kaydı Firebase'e yazılır.
- **Sesli çağrı:** Mama dökülürken microSD karttaki ses kaydı çalınır.
- **Mama takibi:** Kaptaki ve haznede kalan mama uygulamada görünür.

## Mimari

![Sistem mimarisi](docs-report/images/mimari.png)

İki kart Firebase üzerinden haberleşir: ana kart `/camera/trigger` değerini `true` yapar, ESP32-CAM bunu okuyup fotoğraf çeker.

| Klasör | İçerik |
|---|---|
| `firmware-wroom32/` | Ana kart (ESP32-WROOM-32D): sensörler, motor, ses, Blynk, Firebase |
| `firmware-esp32cam/` | ESP32-CAM: fotoğraf, Telegram, Firebase kaydı |
| `hardware-3d/` | Fritzing devresi, STL parçaları ve CAD modeli |
| `docs-report/` | Rapor ve görseller |

## Kurulum

Gerekenler: [PlatformIO](https://platformio.org/), bir Blynk şablonu, bir Firebase Realtime Database ve [@BotFather](https://t.me/BotFather) ile açılmış bir Telegram botu.

1. Depoyu klonlayın. İki firmware klasörünü PlatformIO'da ayrı projeler olarak açın.
2. `platformio.ini` dosyalarındaki `upload_port` ve `monitor_port` değerlerini kendi portunuza göre değiştirin.
3. Aşağıdaki bilgileri girin. **Gerçek şifre ve anahtarları commit'lemeyin.**

   `firmware-wroom32/include/config.h`: `WIFI_SSID`, `WIFI_PASSWORD`, `FIREBASE_API_KEY`, `FIREBASE_DB_URL`

   `firmware-wroom32/include/secrets.h` (yeni dosya):

   ```cpp
   #define BLYNK_TEMPLATE_ID   "..."
   #define BLYNK_TEMPLATE_NAME "..."
   #define BLYNK_AUTH_TOKEN    "..."
   ```

   `firmware-esp32cam/include/secrets.h`:

   ```cpp
   #define WIFI_SSID          "..."
   #define WIFI_PASS          "..."
   #define TELEGRAM_BOT_TOKEN "..."
   #define TELEGRAM_CHAT_ID   "..."
   #define FIREBASE_DB_URL    "https://proje-adi.firebaseio.com"  // sonunda / olmadan
   #define FIREBASE_AUTH      "..."
   ```

4. Firebase'de anonim oturum açmayı etkinleştirin.
5. Ses kaydını microSD karta `0001.mp3` adıyla kopyalayın.
6. Her iki projede `pio run -t upload` komutunu çalıştırın. Ana kart açılırken kap boş olmalıdır, çünkü terazi o anda sıfırlanır.

### Blynk veri akışları

| Pin | Ad | Yön |
|---|---|---|
| V0 | BESLE | Uygulama → cihaz |
| V1 | Haznedeki miktar (0-2000 g) | Cihaz → uygulama |
| V2 | Besleme saati | Uygulama → cihaz |
| V3 | Porsiyon (5-100 g) | İki yönlü |
| V4 | Son ziyaret | Cihaz → uygulama |
| V5 | Hazneyi Doldurdum | Uygulama → cihaz |
| V6 | Kaptaki miktar (0-150 g) | Cihaz → uygulama |
| V7 | Zamanlayıcıyı Kaydet | Uygulama → cihaz |
| V8 | Ölçümü Sıfırla | Uygulama → cihaz |

### Seri monitör komutları (ana kart, 115200 baud)

`f`: besle, `a`: sesi çal, `w`: ağırlığı göster, `t`: teraziyi sıfırla

## Donanım ve 3D Tasarım

### Devre

ESP32 DevKit sensörleri, motoru ve sesi yönetir. ESP32-CAM fotoğraf çeker. İki kart arasında sinyal kablosu yoktur, yalnızca 5V ve GND hattı ortaktır.

![Breadboard görünümü](hardware-3d/PawFeed_Devre_breadboard.jpg)

![Devre şeması](hardware-3d/PawFeed_Devre_sema.jpg)

Fritzing dosyası: [PawFeed_Devre.fzz](hardware-3d/PawFeed_Devre.fzz)

- **HC-SR04:** Hayvanın yaklaştığını algılar
- **28BYJ-48 + ULN2003:** Mama burgusunu döndürür
- **DFPlayer Mini + hoparlör:** Ses çalar
- **HX711 + yük hücresi:** Ağırlık ölçer
- **ESP32-CAM:** Fotoğraf çeker

| Birim | ESP32 pinleri |
|---|---|
| HC-SR04 | TRIG → 5, ECHO → 17 (1 kΩ / 2,2 kΩ gerilim bölücüyle) |
| HX711 | DT → 19, SCK → 18 |
| ULN2003 | IN1 → 25, IN2 → 26, IN3 → 32, IN4 → 33 |
| DFPlayer Mini | TX → 16, RX → 22 (1 kΩ ile) |

Besleme: 5V 3A adaptör. Bilgisayardan kod yüklerken adaptörün 5V hattını karttan ayırın.

### 3D baskı parçaları

- [hopper.stl](hardware-3d/stl/hopper.stl): Mama haznesi, 190 × 210 × 160 mm
- [lid.stl](hardware-3d/stl/lid.stl): Üst kapak, 190 × 221,5 × 10 mm
- [base.stl](hardware-3d/stl/base.stl): Gövde, 190 × 210 × 115 mm
- [cover.stl](hardware-3d/stl/cover.stl): Alt kapak, 190 × 210 × 15 mm
- [auger.stl](hardware-3d/stl/auger.stl): Burgu, 44 × 140 × 44 mm
- [spout.stl](hardware-3d/stl/spout.stl): Mama çıkış oluğu, 54 × 45 × 36 mm
- [tray.stl](hardware-3d/stl/tray.stl): Kase tepsisi, 150 × 164 × 8 mm
- [bowl.stl](hardware-3d/stl/bowl.stl): Mama kasesi, 120 × 120 × 26 mm

Düzenlenebilir CAD modeli: [mila-feeder.step](hardware-3d/mila-feeder.step)

Tasarım için yapay zeka ve 3D yazıcıdan yararlanılmıştır.

## Ekip

Nureddin Can Erdeğer, Elif Avcu, Rana Nil Birinci
