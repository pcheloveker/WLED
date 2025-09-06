#include "wled.h"

// Police Flash Effect: moving lights from edges to center and back
static uint16_t mode_police_flash(void) {
  static int16_t leftPos = 0;
  static int16_t rightPos = 0;
  static int8_t direction = 1;
  static uint32_t colorChangeTime = 0;
  static uint8_t colorIndex = 0;
  
  // Initialize positions
  if (leftPos == 0 && rightPos == 0) {
    leftPos = 0;
    rightPos = SEGLEN - 1;
  }
  
  // Colors: red and blue
  uint32_t colors[] = {RED, BLUE};
  uint32_t leftColor = colors[colorIndex];
  uint32_t rightColor = colors[(colorIndex + 1) % 2]; // Opposite color
  
  SEGMENT.fadeToBlackBy(25);

  if (direction == 1) {
    // Movement towards center
    for (int16_t i = leftPos; i < leftPos + 10; i++) {
      if ((uint32_t)i < SEGLEN) SEGMENT.setPixelColor((uint16_t)i, leftColor);
    }
    for (int16_t i = rightPos; i > rightPos - 10; i--) {
      if (i >= 0 && (uint32_t)i < SEGLEN) SEGMENT.setPixelColor((uint16_t)i, rightColor);
    }

    leftPos++;
    rightPos--;

    if (leftPos + 10 >= rightPos - 10) {
      direction = -1;
    }
  } else {
    // Return to edges
    for (int16_t i = leftPos; i > leftPos - 10; i--) {
      if (i >= 0 && (uint32_t)i < SEGLEN) SEGMENT.setPixelColor((uint16_t)i, leftColor);
    }
    for (int16_t i = rightPos; i < rightPos + 10; i++) {
      if ((uint32_t)i < SEGLEN) SEGMENT.setPixelColor((uint16_t)i, rightColor);
    }

    leftPos--;
    rightPos++;

    // Complete cycle finished
    if (leftPos <= 0 && (uint32_t)rightPos >= SEGLEN - 1) {
      direction = 1;
      
      // Change color only at complete cycle
      if (strip.now - colorChangeTime > 1000) { // 1 second delay
        colorIndex = (colorIndex + 1) % 2;
        colorChangeTime = strip.now;
      }
    }
  }

  return 10; // Delay between frames (ms)
}

static const char _data_FX_MODE_POLICE_FLASH[] PROGMEM = "Police Flash@!;Speed;Intensity;Custom1;Custom2;";

/////////////////////
//  UserMod Class  //
/////////////////////

class PoliceFlashEffectUsermod : public Usermod {
 private:
  bool enabled = true;
  bool buttonPressed = false;
  uint32_t lastButtonPress = 0;
  uint8_t previousEffect = 0;
  bool effectActive = false;
  uint8_t policeFlashEffectId = 255; // Will be set to actual ID after adding effect
  
 public:
  void setup() override {
    // Add the Police Flash effect and get its actual ID
    policeFlashEffectId = strip.addEffect(255, &mode_police_flash, _data_FX_MODE_POLICE_FLASH);
    
    // Debug: print the actual effect ID
    DEBUG_PRINT(F("Police Flash effect ID: "));
    DEBUG_PRINTLN(policeFlashEffectId);
  }
  
  void loop() override {
    if (!enabled) return;
    
    // This effect doesn't use buttons, it's just available as a regular effect
  }
  
  // Handle API requests
  void connected() override {
    // Add API endpoints when WiFi is connected
    server.on(F("/police_flash"), HTTP_POST, [this](AsyncWebServerRequest *request) {
      // Activate the effect
      strip.getSegment(0).setMode(policeFlashEffectId);
      request->send(200, "application/json", "{\"status\":\"Police Flash effect activated\"}");
    });
    
    server.on(F("/police_flash"), HTTP_GET, [this](AsyncWebServerRequest *request) {
      char response[200];
      snprintf(response, sizeof(response), 
              "{\"effect_id\":%u}",
              policeFlashEffectId);
      request->send(200, "application/json", response);
    });
  }
  
  uint16_t getId() override { return USERMOD_ID_UNSPECIFIED; }
};

static PoliceFlashEffectUsermod police_flash_effect;
REGISTER_USERMOD(police_flash_effect);
