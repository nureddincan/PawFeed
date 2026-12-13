#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include "esp_camera.h"
#include "secrets.h"
#include <HTTPClient.h>

// Values from Telegram's response, saved to Firebase
String lastFileId = "";
long lastMessageId = 0;

// Find the last "key":"value" text in the response (Telegram lists the largest photo last)
String extractLastString(const String &src, const char *key) {
  int pos = src.lastIndexOf(key);
  if (pos < 0) return "";
  pos += strlen(key);
  int end = src.indexOf('"', pos);
  return end < 0 ? "" : src.substring(pos, end);
}

// Find the number after "key":
long extractNumber(const String &src, const char *key) {
  int pos = src.indexOf(key);
  if (pos < 0) return 0;
  return src.substring(pos + strlen(key)).toInt();
}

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
  bool ok = statusLine.indexOf("200") > 0;

  // Read the rest of the response (headers + JSON body)
  String response = "";
  startTime = millis();
  while ((client.connected() || client.available()) && millis() - startTime < 5000) {
    if (client.available()) response += (char)client.read();
    else delay(5);
  }
  client.stop();

  if (ok) {
    lastMessageId = extractNumber(response, "\"message_id\":");
    lastFileId = extractLastString(response, "\"file_id\":\"");
  }
  return ok;
}

// Build a Firebase REST URL for a path, e.g. "/camera/trigger"
String firebaseUrl(const char *path) {
  String url = String(FIREBASE_DB_URL) + path + ".json";
  if (strlen(FIREBASE_AUTH) > 0) url += "?auth=" FIREBASE_AUTH;
  return url;
}

// Save a photo record to Firebase Realtime Database: POST creates /photos/{push id}
bool savePhotoRecordToFirebase(size_t photoBytes) {
  WiFiClientSecure client;
  client.setInsecure();  // certificate check disabled, for testing only
  HTTPClient http;
  if (!http.begin(client, firebaseUrl("/photos"))) return false;
  http.addHeader("Content-Type", "application/json");

  // {".sv":"timestamp"} makes Firebase write its own server time (ms), no NTP needed
  String body = String("{\"zaman\":{\".sv\":\"timestamp\"},") +
                "\"boyut\":" + String(photoBytes) + "," +
                "\"telegram_message_id\":" + String(lastMessageId) + "," +
                "\"telegram_file_id\":\"" + lastFileId + "\"}";

  int code = http.POST(body);
  Serial.printf("Firebase HTTP %d\n", code);
  if (code > 0) Serial.println(http.getString());  // e.g. {"name":"-Nx..."}
  http.end();
  return code == 200;
}

// Read /camera/trigger, returns true only if the value is true
bool readCameraTrigger() {
  WiFiClientSecure client;
  client.setInsecure();
  HTTPClient http;
  if (!http.begin(client, firebaseUrl("/camera/trigger"))) return false;
  int code = http.GET();
  String body = (code == 200) ? http.getString() : "";
  http.end();
  if (code != 200) Serial.printf("Trigger read HTTP %d\n", code);
  return body == "true";
}

// Set /camera/trigger back to false so the same trigger is not handled twice
bool resetCameraTrigger() {
  WiFiClientSecure client;
  client.setInsecure();
  HTTPClient http;
  if (!http.begin(client, firebaseUrl("/camera/trigger"))) return false;
  http.addHeader("Content-Type", "application/json");
  int code = http.PUT("false");
  http.end();
  return code == 200;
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

  // s->set_whitebal(s, 1);       // auto white balance
  // s->set_awb_gain(s, 1);       // auto white balance gain
  // s->set_exposure_ctrl(s, 1);  // auto exposure
  // s->set_gain_ctrl(s, 1);      // auto gain
  // s->set_gainceiling(s, GAINCEILING_8X);  // limit gain -> less noise
  // s->set_bpc(s, 1);            // bad pixel correction
  // s->set_wpc(s, 1);            // white (hot) pixel correction
  // s->set_lenc(s, 1);           // lens shading (dark corners) correction
  // s->set_raw_gma(s, 1);        // gamma correction

  // Discard the first frames, exposure/white balance may not be adjusted yet
  for (int i = 0; i < 12; i++) {
    camera_fb_t *oldFrame = esp_camera_fb_get();
    if (oldFrame) esp_camera_fb_return(oldFrame);
    delay(100);
  }

  bool telegramOk = false;
  size_t photoBytes = 0;

  camera_fb_t *fb = esp_camera_fb_get();
  if (!fb) {
    Serial.println("Capture failed");
  } else {
    Serial.printf("Photo OK: %u bytes\n", fb->len);
    photoBytes = fb->len;
    telegramOk = sendPhotoToTelegram(fb);
    Serial.println(telegramOk ? "Telegram OK" : "Telegram ERROR");
    esp_camera_fb_return(fb);  // release the buffer
  }

  // Turn the camera off so the OV5640 does not heat up between photos
  esp_camera_deinit();
  pinMode(32, OUTPUT);
  digitalWrite(32, HIGH);  // PWDN = HIGH -> sensor power-down
  Serial.println("Camera OFF");

  // Save the record after the camera is off, the sensor is not needed for it
  if (telegramOk) {
    Serial.println(savePhotoRecordToFirebase(photoBytes) ? "Firebase OK" : "Firebase ERROR");
  }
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

  // Clear any trigger left over from before this board started
  resetCameraTrigger();
  Serial.println("Ready: waiting for /camera/trigger (or press any key for a test photo)");
}

void loop() {
  const unsigned long TRIGGER_POLL_MS = 2000;  // check Firebase every 2 seconds, less load and heat
  static unsigned long lastPollMs = 0;

  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("WiFi lost, reconnecting");
    connectWiFi();
  }

  // Manual test: any key in the serial monitor takes a photo
  if (Serial.available()) {
    // Clear everything typed (e.g. Enter adds extra characters) so one press = one photo
    delay(50);
    while (Serial.available()) Serial.read();
    takeAndSendPhoto();
    Serial.println("Ready: waiting for /camera/trigger");
  }

  // Trigger from the distance sensor (main ESP32 sets /camera/trigger = true)
  if (millis() - lastPollMs >= TRIGGER_POLL_MS) {
    lastPollMs = millis();
    if (readCameraTrigger()) {
      Serial.println("Trigger received");
      resetCameraTrigger();   // reset first, so a new trigger during upload is not lost
      takeAndSendPhoto();
      Serial.println("Ready: waiting for /camera/trigger");
    }
  }

  delay(10);
}
