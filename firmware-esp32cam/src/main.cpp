#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include "esp_camera.h"
#include "secrets.h"

// Configure the camera pins and image settings (AI Thinker ESP32-CAM)
bool initCamera() {
  camera_config_t config = {}; // A structure to hold the camera configuration
  // Initialize all fields to zero

  // Control pins
  config.pin_pwdn = 32; // power down pin, set to -1 if not used
  config.pin_reset = -1;  // not connected
  config.pin_xclk = 0; // clock signal for the camera
  config.pin_sccb_sda = 26; // I2C data line for camera control
  config.pin_sccb_scl = 27; // I2C clock line for camera control

  // Parallel data pins that carry the pixel data from the camera to the ESP32
  config.pin_d7 = 35; 
  config.pin_d6 = 34;
  config.pin_d5 = 39;
  config.pin_d4 = 36; 
  config.pin_d3 = 21; 
  config.pin_d2 = 19;
  config.pin_d1 = 18; 
  config.pin_d0 = 5;

  // Synchronization pins
  config.pin_vsync = 25;
  config.pin_href = 23;
  config.pin_pclk = 22;

  // Clock signal for the camera
  config.xclk_freq_hz = 20000000;
  config.ledc_timer = LEDC_TIMER_0;
  config.ledc_channel = LEDC_CHANNEL_0;

  // Image settings
  config.pixel_format = PIXFORMAT_JPEG;
  config.frame_size = FRAMESIZE_VGA;  // 640x480
  config.jpeg_quality = 12;           // 0-63, lower means better quality
  config.fb_count = 1;                // number of frame buffers

  return esp_camera_init(&config) == ESP_OK;
}

// Upload the photo to Telegram with an HTTPS multipart POST request
bool sendPhotoToTelegram(camera_fb_t *fb) {
  WiFiClientSecure client;
  client.setInsecure();  // certificate check disabled, for testing only
  if (!client.connect("api.telegram.org", 443)) return false;

  // Request body: text part before the image
  String head = "--pawfeed\r\n"
    "Content-Disposition: form-data; name=\"chat_id\"\r\n\r\n"
    TELEGRAM_CHAT_ID "\r\n--pawfeed\r\n"
    "Content-Disposition: form-data; name=\"photo\"; filename=\"photo.jpg\"\r\n"
    "Content-Type: image/jpeg\r\n\r\n";
  // Request body: closing boundary after the image
  String tail = "\r\n--pawfeed--\r\n";

  // HTTP headers
  client.println("POST /bot" TELEGRAM_BOT_TOKEN "/sendPhoto HTTP/1.1");
  client.println("Host: api.telegram.org");
  client.println("Content-Type: multipart/form-data; boundary=pawfeed");
  client.printf("Content-Length: %u\r\n", head.length() + fb->len + tail.length());
  client.println("Connection: close");
  client.println();  // empty line ends the headers

  // Send the body, image in small chunks
  client.print(head);
  const size_t CHUNK_SIZE = 1024;
  for (size_t i = 0; i < fb->len; i += CHUNK_SIZE) {
    client.write(fb->buf + i, min(CHUNK_SIZE, fb->len - i));
  }
  client.print(tail);

  // Wait up to 10 seconds for the response
  unsigned long startTime = millis();
  while (!client.available() && client.connected() && millis() - startTime < 10000) {
    delay(10);
  }

  String statusLine = client.readStringUntil('\n');
  Serial.println(statusLine);
  client.stop();
  return statusLine.indexOf("200") > 0;
}

void setup() {
  Serial.begin(115200);
  delay(2000);

  if (!initCamera()) {
    Serial.println("Camera ERROR");
    return;
  }
  Serial.println("Camera OK");

  WiFi.begin(WIFI_SSID, WIFI_PASS);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nWiFi OK");

  // Discard the first frames, exposure may not be adjusted yet
  for (int i = 0; i < 3; i++) {
    camera_fb_t *oldFrame = esp_camera_fb_get();
    if (oldFrame) esp_camera_fb_return(oldFrame);
    delay(300);
  }

  // Take the actual photo
  camera_fb_t *fb = esp_camera_fb_get();
  if (!fb) {
    Serial.println("Capture failed");
    return;
  }
  Serial.printf("Photo OK: %u bytes\n", fb->len);

  Serial.println(sendPhotoToTelegram(fb) ? "Telegram OK" : "Telegram ERROR");
  esp_camera_fb_return(fb);  // release the buffer
}

void loop() {}  // nothing to repeat in this test