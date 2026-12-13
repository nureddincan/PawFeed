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
  config.xclk_freq_hz = 10000000;
  config.ledc_timer = LEDC_TIMER_0;
  config.ledc_channel = LEDC_CHANNEL_0;

  // Image settings
  config.pixel_format = PIXFORMAT_JPEG;
  config.frame_size = FRAMESIZE_HD;  // 1280x720
  config.jpeg_quality = 10;           // 0-63, lower means better quality
  config.fb_count = 1;                // number of frame buffers
  config.fb_location = CAMERA_FB_IN_PSRAM;  // store frame buffers in PSRAM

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

// Init camera, let exposure settle, take one photo, send it, then power the sensor down
void takeAndSendPhoto() {
  if (!initCamera()) {
    Serial.println("Camera ERROR");
    return;
  }
  Serial.println("Camera ON");

  sensor_t *s = esp_camera_sensor_get();
  Serial.printf("Sensor PID: 0x%x\n", s->id.PID);  // 0x5640 means OV5640

  s->set_whitebal(s, 1);       // auto white balance
  s->set_awb_gain(s, 1);       // auto white balance gain
  s->set_exposure_ctrl(s, 1);  // auto exposure
  s->set_gain_ctrl(s, 1);      // auto gain
  s->set_gainceiling(s, GAINCEILING_8X);  // limit gain -> less noise
  s->set_bpc(s, 1);            // bad pixel correction
  s->set_wpc(s, 1);            // white (hot) pixel correction
  s->set_lenc(s, 1);           // lens shading (dark corners) correction
  s->set_raw_gma(s, 1);        // gamma correction

  // Discard the first frames, exposure/white balance may not be adjusted yet
  for (int i = 0; i < 12; i++) {
    camera_fb_t *oldFrame = esp_camera_fb_get();
    if (oldFrame) esp_camera_fb_return(oldFrame);
    delay(100);
  }

  camera_fb_t *fb = esp_camera_fb_get();
  if (!fb) {
    Serial.println("Capture failed");
  } else {
    Serial.printf("Photo OK: %u bytes\n", fb->len);
    Serial.println(sendPhotoToTelegram(fb) ? "Telegram OK" : "Telegram ERROR");
    esp_camera_fb_return(fb);  // release the buffer
  }

  // Turn the camera off so the OV5640 does not heat up between photos
  esp_camera_deinit();
  pinMode(32, OUTPUT);
  digitalWrite(32, HIGH);  // PWDN = HIGH -> sensor power-down
  Serial.println("Camera OFF");
}

void connectWiFi() {
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nWiFi OK");
}

void setup() {
  Serial.begin(115200);
  delay(2000);

  // Keep the sensor powered down until a photo is requested
  pinMode(32, OUTPUT);
  digitalWrite(32, HIGH);

  connectWiFi();
  Serial.println("Ready: press any key in the serial monitor to take a photo");
}

void loop() {
  if (Serial.available()) {
    // Clear everything typed (e.g. Enter adds extra characters) so one press = one photo
    delay(50);
    while (Serial.available()) Serial.read();

    if (WiFi.status() != WL_CONNECTED) {
      Serial.println("WiFi lost, reconnecting");
      connectWiFi();
    }

    takeAndSendPhoto();
    Serial.println("Ready: press any key for another photo");
  }
  delay(10);
}
