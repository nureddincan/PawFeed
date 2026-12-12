# PawFeed

ESP32 tabanlı akıllı mama kabı.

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

Pin bağlantıları yukarıdaki devre şemasındadır.

Besleme: 5V 3A adaptör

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
