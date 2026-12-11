#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include "esp_camera.h"
#include "secrets.h"

bool kameraBaslat() {
  camera_config_t c = {};
  c.pin_pwdn = 32;  c.pin_reset = -1;  c.pin_xclk = 0;
  c.pin_sccb_sda = 26;  c.pin_sccb_scl = 27;
  c.pin_d7 = 35; c.pin_d6 = 34; c.pin_d5 = 39; c.pin_d4 = 36;
  c.pin_d3 = 21; c.pin_d2 = 19; c.pin_d1 = 18; c.pin_d0 = 5;
  c.pin_vsync = 25;  c.pin_href = 23;  c.pin_pclk = 22;
  c.xclk_freq_hz = 20000000;
  c.ledc_timer = LEDC_TIMER_0;
  c.ledc_channel = LEDC_CHANNEL_0;
  c.pixel_format = PIXFORMAT_JPEG;
  c.frame_size = FRAMESIZE_VGA;
  c.jpeg_quality = 12;
  c.fb_count = 1;
  return esp_camera_init(&c) == ESP_OK;
}

bool telegramaGonder(camera_fb_t *fb) {
  WiFiClientSecure client;
  client.setInsecure();  // test icin sertifika dogrulamasi kapali
  if (!client.connect("api.telegram.org", 443)) return false;

  String bas = "--pawfeed\r\n"
    "Content-Disposition: form-data; name=\"chat_id\"\r\n\r\n"
    TELEGRAM_CHAT_ID "\r\n--pawfeed\r\n"
    "Content-Disposition: form-data; name=\"photo\"; filename=\"foto.jpg\"\r\n"
    "Content-Type: image/jpeg\r\n\r\n";
  String son = "\r\n--pawfeed--\r\n";

  client.println("POST /bot" TELEGRAM_BOT_TOKEN "/sendPhoto HTTP/1.1");
  client.println("Host: api.telegram.org");
  client.println("Content-Type: multipart/form-data; boundary=pawfeed");
  client.printf("Content-Length: %u\r\n", bas.length() + fb->len + son.length());
  client.println("Connection: close");
  client.println();

  client.print(bas);
  for (size_t i = 0; i < fb->len; i += 1024) {
    client.write(fb->buf + i, min((size_t)1024, fb->len - i));
  }
  client.print(son);

  unsigned long t = millis();
  while (!client.available() && client.connected() && millis() - t < 10000) delay(10);
  String durum = client.readStringUntil('\n');
  Serial.println(durum);
  client.stop();
  return durum.indexOf("200") > 0;
}

void setup() {
  Serial.begin(115200);
  delay(2000);

  if (!kameraBaslat()) { Serial.println("Kamera HATASI"); return; }
  Serial.println("Kamera OK");

  WiFi.begin(WIFI_SSID, WIFI_PASS);
  while (WiFi.status() != WL_CONNECTED) { delay(500); Serial.print("."); }
  Serial.println("\nWiFi OK");

  // ilk kareler karanlik olabilir, atla
  for (int i = 0; i < 3; i++) {
    camera_fb_t *eski = esp_camera_fb_get();
    if (eski) esp_camera_fb_return(eski);
    delay(300);
  }

  camera_fb_t *fb = esp_camera_fb_get();
  if (!fb) { Serial.println("Foto alinamadi"); return; }
  Serial.printf("Foto OK: %u bayt\n", fb->len);

  Serial.println(telegramaGonder(fb) ? "Telegram OK" : "Telegram HATASI");
  esp_camera_fb_return(fb);
}

void loop() {}