#include "wled.h"

// Green Signal Effect: two green fronts moving from opposite ends towards each other
static uint16_t mode_green_signal(void) {
  static uint16_t leftPos = 0;
  static uint16_t rightPos = 0;
  static uint32_t lastReset = 0;
  static bool isRunning = true;
  
  // Check if we need to reset (collision detected)
  if ((uint32_t)(leftPos + 10) >= SEGLEN - rightPos) {
    if (strip.now - lastReset > 150) { // 150ms pause
      leftPos = 0;
      rightPos = 0;
      lastReset = strip.now;
      isRunning = true;
    } else {
      isRunning = false;
    }
  }
  
  if (isRunning) {
    SEGMENT.fadeToBlackBy(25); // Smooth fading

    // Left front (10 LEDs)
    for (uint16_t i = leftPos; i < leftPos + 10; i++) {
      if (i < SEGLEN) SEGMENT.setPixelColor(i, GREEN);
    }

    // Right front (10 LEDs from the end)
    for (int16_t i = (int16_t)SEGLEN - rightPos - 1; i >= (int16_t)SEGLEN - rightPos - 10; i--) {
      if (i >= 0) SEGMENT.setPixelColor((uint16_t)i, GREEN);
    }

    leftPos++;
    rightPos++;
  } else {
    delay(500); // Pause when not running
  }

  return 10; // Delay between frames (ms)
}

static const char _data_FX_MODE_GREEN_SIGNAL[] PROGMEM = "Green Signal@!;Speed;Intensity;Custom1;Custom2;";

/////////////////////
//  UserMod Class  //
/////////////////////

class GreenSignalEffectUsermod : public Usermod {
 private:
  bool enabled = true;
  bool buttonPressed = false;
  uint32_t lastButtonPress = 0;
  uint8_t previousEffect = 0;
  bool effectActive = false;
  uint8_t greenSignalEffectId = 255; // Will be set to actual ID after adding effect
  
 public:
  void setup() override {
    // Add the Green Signal effect and get its actual ID
    greenSignalEffectId = strip.addEffect(255, &mode_green_signal, _data_FX_MODE_GREEN_SIGNAL);
    
    // Debug: print the actual effect ID
    DEBUG_PRINT(F("Green Signal effect ID: "));
    DEBUG_PRINTLN(greenSignalEffectId);
  }
  
  void loop() override {
    if (!enabled) return;
    
    // This effect doesn't use buttons, it's just available as a regular effect
  }
  
  // Handle API requests
  void connected() override {
    // Add API endpoints when WiFi is connected
    server.on(F("/green_signal"), HTTP_POST, [this](AsyncWebServerRequest *request) {
      // Activate the effect
      strip.getSegment(0).setMode(greenSignalEffectId);
      request->send(200, "application/json", "{\"status\":\"Green Signal effect activated\"}");
    });
    
    server.on(F("/green_signal"), HTTP_GET, [this](AsyncWebServerRequest *request) {
      char response[200];
      snprintf(response, sizeof(response), 
              "{\"effect_id\":%u}",
              greenSignalEffectId);
      request->send(200, "application/json", response);
    });
  }
  
  uint16_t getId() override { return USERMOD_ID_UNSPECIFIED; }
};

static GreenSignalEffectUsermod green_signal_effect;
REGISTER_USERMOD(green_signal_effect);
