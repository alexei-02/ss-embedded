/**********************************************************************
  Filename    : Camera MQTT Client
  Description : ESP32-CAM MQTT Image Transfer
**********************************************************************/
#include "esp_camera.h"
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <PubSubClient.h>
// CAMERA_MODEL is defined in platformio.ini
#include "camera_pins.h"

// ===========================
// Configuration
// ===========================
const char* ssid     = "iPhoneAnd";       // TODO: Modificați cu SSID-ul rețelei voastre
const char* password = "parolagratis";     // TODO: Modificați cu parola rețelei voastre
const char* mqtt_server = "172.20.10.6"; // TODO: Modificați cu IP-ul calculatorului (ip addr / ipconfig)
const int mqtt_port = 8883;

// Topics
const char* TOPIC_COMMAND = "ssproject/commands";
const char* TOPIC_IMAGE   = "ssproject/images";

const char* ca_cert = R"EOF(
-----BEGIN CERTIFICATE-----
MIIDDzCCAfegAwIBAgIUOFfhUYOWFZPnb+UiE9SM/LZHnyAwDQYJKoZIhvcNAQEL
BQAwGDEWMBQGA1UEAwwNU1MtUHJvamVjdC1DQTAeFw0yNjAzMzAxODA1MTJaFw0y
NzAzMzAxODA1MTJaMBYxFDASBgNVBAMMCzE3Mi4yMC4xMC42MIIBIjANBgkqhkiG
9w0BAQEFAAOCAQ8AMIIBCgKCAQEA3dwNc1lkMw8V7oQc/luEZdzSGnCp8xKD1QHv
fZZXAGAbh0xyGyJHAPmz/qOaMcEhWIxUTNJniEIYgpGGeE75EhBS7emdk13QHgAr
gDa9fj+9cz0bHAAlVtP2I5mbsukeVuxg0SCHObAQOvO9/q3+ce5WbbnNO5Xw1iNT
MYr9TXiU0k2G2HIC2v3Nt8rkn9mj2SrmP9KTDC0TfiwXSlsJ04sK1r6erPPNIskP
+jl9BMkH+ENpAZstjaeOVGLqkGam6W//W1/eFhAy2sbP8yTckt27fMeZqh7N3w0U
f0qIAFtu+5v67JiFYV65bIhDdcS13H7Ke8ey4wtgiz01prPIrwIDAQABo1MwUTAP
BgNVHREECDAGhwSsFAoGMB0GA1UdDgQWBBSUxTl+pjhiKE6JKWMX7Uu1IbUIVTAf
BgNVHSMEGDAWgBQEyOcsIaamKNVMW57TX7uGfv7tFDANBgkqhkiG9w0BAQsFAAOC
AQEAehX9vwgaRZw1jDU6ejlpV9yGrr7R7RtADLqcxuYMDm5//m3iR4h1cUI1PsDo
kaJVKrmv+vtomlT5aosQ7IAP12TSxLPr8YFZs2jAg1pyGEKcmcjiIXdWWNldAZ0M
gzNyQyGuCZ90Y4pczzNiBdrUfy33kL2EkMh57TYaxhUy8FBqthP6D6It0OMZAvAI
Jo74eHnUwZSYV/JaCbQb4nqcBPz+wbKnv2790WR7h0ABEJkTKyIWtn6ulkIkTcaT
34/Rptorh3VNaMGyC3MqO9J3yUYCM5Useh8PydViZQn8T5h2zS32B9do8czWYeD8
05AGn7bN97xl3YEriAyrhtOxPQ==
-----END CERTIFICATE-----
)EOF";


WiFiClientSecure espClient;
PubSubClient client(espClient);

// State variables
bool streaming = false;
bool take_one_picture = false;
unsigned long last_capture_time = 0;
const unsigned long STREAM_INTERVAL = 100; // ms

void setup_camera() {
  camera_config_t config = {};
  config.ledc_channel    = LEDC_CHANNEL_0;
  config.ledc_timer      = LEDC_TIMER_0;
  config.pin_d0          = Y2_GPIO_NUM;
  config.pin_d1          = Y3_GPIO_NUM;
  config.pin_d2          = Y4_GPIO_NUM;
  config.pin_d3          = Y5_GPIO_NUM;
  config.pin_d4          = Y6_GPIO_NUM;
  config.pin_d5          = Y7_GPIO_NUM;
  config.pin_d6          = Y8_GPIO_NUM;
  config.pin_d7          = Y9_GPIO_NUM;
  config.pin_xclk        = XCLK_GPIO_NUM;
  config.pin_pclk        = PCLK_GPIO_NUM;
  config.pin_vsync       = VSYNC_GPIO_NUM;
  config.pin_href        = HREF_GPIO_NUM;
  config.pin_sccb_sda    = SIOD_GPIO_NUM;
  config.pin_sccb_scl    = SIOC_GPIO_NUM;
  config.pin_pwdn        = PWDN_GPIO_NUM;
  config.pin_reset       = RESET_GPIO_NUM;
  config.xclk_freq_hz    = 20000000;
  config.pixel_format    = PIXFORMAT_JPEG;

  if (psramFound()) {
    //Serial.println("PSRAM found!");
    config.frame_size    = FRAMESIZE_VGA;
    config.jpeg_quality  = 12;
    config.fb_count      = 2;
  } else {
    //Serial.println("No PSRAM found, using DRAM");
    config.frame_size    = FRAMESIZE_SVGA;
    config.jpeg_quality  = 12;
    config.fb_count      = 1;
    config.fb_location   = CAMERA_FB_IN_DRAM;
  }

  //Serial.println("Initializing camera...");
  esp_err_t err = esp_camera_init(&config);
  if (err != ESP_OK) {
    //Serial.printf("Camera init failed with error 0x%x\n", err);
    return;
  }
  //Serial.println("Camera Ready!");
}

void callback(char* topic, byte* payload, unsigned int length) {
  String message;
  for (unsigned int i = 0; i < length; i++) {
    message += (char)payload[i];
  }

  Serial.printf("Received topic: %s | message: %s\n", topic, message.c_str());

  if (String(topic) == TOPIC_COMMAND) {
    if (message == "CAPTURE") {
      take_one_picture = true;
      Serial.println("CAPTURE command received");
    } else if (message == "START-LIVE") {
      streaming = true;
      Serial.println("START-LIVE command received");
    } else if (message == "STOP-LIVE") {
      streaming = false;
      Serial.println("STOP-LIVE command received");
    }
  }
}

void reconnect() {
  while (!client.connected()) {
    Serial.println("Attempting MQTT connection...");

    String clientId = "ESP32CamClient-";
    clientId += String(random(0xffff), HEX);

    if (client.connect(clientId.c_str())) {
      Serial.println("MQTT connected!");
      bool subOk = client.subscribe(TOPIC_COMMAND);
      Serial.printf("Subscribe to %s: %s\n", TOPIC_COMMAND, subOk ? "OK" : "FAILED");
    } else {
      Serial.print("MQTT connect failed, state = ");
      Serial.println(client.state());
      delay(5000);
    }
  }
}

void setup() {
  Serial.begin(115200);
  delay(1000);
  //Serial.println();
  //Serial.println("============================");
  //Serial.println("  ESP32-CAM MQTT Client");
  //Serial.println("============================");
  //Serial.printf("Free heap at start: %u bytes\n", ESP.getFreeHeap());
  //Serial.printf("PSRAM size: %u bytes\n", ESP.getPsramSize());

  setup_camera();

  //Serial.printf("Connecting to WiFi: %s\n", ssid);
  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    //Serial.print(".");
  }
  //Serial.printf("\nWiFi connected! IP: %s\n", WiFi.localIP().toString().c_str());

  espClient.setCACert(ca_cert);

  client.setServer(mqtt_server, mqtt_port);
  client.setCallback(callback);
  client.setBufferSize(65000);

}

void captureAndPublish() {
  camera_fb_t *fb = esp_camera_fb_get();
  if (!fb) {
    Serial.println("Camera capture failed");
    return;
  }

  Serial.printf("Captured image size: %u bytes\n", fb->len);

  bool ok = client.publish(TOPIC_IMAGE, (const uint8_t*)fb->buf, fb->len);
  Serial.printf("Publish to %s: %s\n", TOPIC_IMAGE, ok ? "OK" : "FAILED");

  esp_camera_fb_return(fb);
}

unsigned long last_heartbeat = 0;

void loop() {
  if (!client.connected()) {
    //Serial.println("MQTT disconnected, reconnecting...");
    reconnect();
  }
  client.loop();

  unsigned long now = millis();

  // Print a heartbeat every 5 seconds so you know the loop is running
  if (now - last_heartbeat > 5000) {
    //Serial.printf("[heartbeat] millis=%lu connected=%d streaming=%d free_heap=%u\n",
                  // now, client.connected(), streaming, ESP.getFreeHeap());
    last_heartbeat = now;
  }

  if (take_one_picture) {
    //Serial.println("Taking single picture...");
    captureAndPublish();
    take_one_picture = false;
  }

  if (streaming && (now - last_capture_time > STREAM_INTERVAL)) {
    captureAndPublish();
    last_capture_time = now;
  }
}