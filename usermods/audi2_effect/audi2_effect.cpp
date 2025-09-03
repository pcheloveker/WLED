#include "wled.h"

// Global flag to reset the effect state
bool resetAudi2Effect = false;

// Audi 2 Effect: Moving wave with brightening tail (opposite to RED signal)
static uint16_t mode_audi2(void) {
  static uint16_t currentPosition = 0;
  static uint32_t lastStep = 0;
  static uint8_t cycleCount = 0;
  static uint8_t lastEffectMode = 255;
  
  // Check if we need to reset the effect state
  if (resetAudi2Effect || strip.getMainSegment().mode != lastEffectMode) {
    currentPosition = 0;
    lastStep = 0;
    cycleCount = 0;
    resetAudi2Effect = false;
    lastEffectMode = strip.getMainSegment().mode;
    
    // Clear all LEDs when starting/resetting the effect
    SEGMENT.fadeToBlackBy(255);
  }
  
  const uint8_t MAX_CYCLES = 2; // Effect runs only 2 times
  const uint16_t FRAME_DELAY = 1; // 1ms between frames for maximum speed
  
  // Check if it's time to update
  if (strip.now - lastStep >= FRAME_DELAY) {
    
    // Check if we should stop the effect
    if (cycleCount >= MAX_CYCLES) {
      // Effect completed, turn off all LEDs
      SEGMENT.fadeToBlackBy(255);
      return 0;
    }
    
    // Create brightening effect (opposite to fadeToBlackBy)
    // This makes the tail become brighter over time
    for (uint16_t i = 0; i < SEGLEN; i++) {
      uint32_t currentColor = SEGMENT.getPixelColor(i);
      if (currentColor != 0) {
        // Increase brightness of existing pixels (opposite to fadeToBlackBy)
        uint8_t r = (currentColor >> 16) & 0xFF;
        uint8_t g = (currentColor >> 8) & 0xFF;
        uint8_t b = currentColor & 0xFF;
        
        // Brighten by reducing the "darkness"
        r = r + ((255 - r) * 40 / 255); // Brighten by 40/255
        g = g + ((255 - g) * 40 / 255);
        b = b + ((255 - b) * 40 / 255);
        
        // Ensure we don't exceed 255
        if (r > 255) r = 255;
        if (g > 255) g = 255;
        if (b > 255) b = 255;
        
        uint32_t brightenedColor = (r << 16) | (g << 8) | b;
        SEGMENT.setPixelColor(i, brightenedColor);
      }
    }
    
    // Add new orange pixels at current position - light up 2 LEDs at once
    if (currentPosition < SEGLEN) {
      // Create orange color with full brightness
      uint32_t orangeColor = (0xFF << 16) | (0x80 << 8) | 0x00; // RGB(255, 128, 0)
      SEGMENT.setPixelColor(currentPosition, orangeColor);
      
      // Also light up the next LED if available
      if (currentPosition + 1 < SEGLEN) {
        SEGMENT.setPixelColor(currentPosition + 1, orangeColor);
      }
    }
    
    // Move forward faster - 2 LEDs per frame
    currentPosition += 2;
    lastStep = strip.now;
    
    // Check if wave has reached the end
    if (currentPosition >= SEGLEN) {
      // Wave complete, start next cycle
      currentPosition = 0;
      cycleCount++;
      
      // Clear all LEDs for next cycle
      SEGMENT.fadeToBlackBy(255);
      
      // Add 200ms delay before next cycle
      return 200;
    }
  }
  
  return 0; // No additional delay - timing controlled by FRAME_DELAY
}

static const char _data_FX_MODE_AUDI2[] PROGMEM = "Audi 2@!;Speed;Intensity;Custom1;Custom2;";

/////////////////////
//  UserMod Class  //
/////////////////////

class Audi2EffectUsermod : public Usermod {
 private:
  bool enabled = true;
  bool buttonPressed = false;
  uint32_t lastButtonPress = 0;
  uint8_t previousEffect = 0;
  bool effectActive = false;
  uint8_t audi2EffectId = 255; // Will be set to actual ID after adding effect
  
  // Button pin configuration - using GPIO14 (D5) to avoid conflict with D3
  int buttonPin = 14; // GPIO14 (D5)
  
 public:
  void setup() override {
    // Add the Audi 2 effect and get its actual ID
    audi2EffectId = strip.addEffect(255, &mode_audi2, _data_FX_MODE_AUDI2);
    
    // Debug: print the actual effect ID
    DEBUG_PRINT(F("Audi 2 effect ID: "));
    DEBUG_PRINTLN(audi2EffectId);
    
    // Setup button pin
    pinMode(buttonPin, INPUT_PULLUP);
  }
  
  void loop() override {
    if (!enabled) return;
    
    // Check button state
    bool currentButtonState = !digitalRead(buttonPin); // Inverted because of pullup
    
    // Detect button press (rising edge)
    if (currentButtonState && !buttonPressed) {
      buttonPressed = true;
      lastButtonPress = millis();
      
      // Start Audi 2 effect
      startAudi2Effect();
    }
    
    // Detect button release (falling edge)
    if (!currentButtonState && buttonPressed) {
      buttonPressed = false;
      
      // Stop effect when button is released
      stopAudi2Effect();
    }
    
    // Check if effect mode changed (effect was restarted via app)
    static uint8_t lastKnownEffectMode = 255;
    uint8_t currentEffectMode = strip.getMainSegment().mode;
    if (currentEffectMode != lastKnownEffectMode) {
      // Effect mode changed
      if (currentEffectMode == audi2EffectId) {
        // Our effect is now active, reset the state
        resetAudi2EffectState();
      }
      lastKnownEffectMode = currentEffectMode;
    }
  }
  
  void startAudi2Effect() {
    if (effectActive) return; // Already active
    
    // Store current effect
    previousEffect = strip.getSegment(0).mode;
    
    // Reset the effect state before starting
    resetAudi2EffectState();
    
    // Activate Audi 2 effect using the correct ID
    strip.getSegment(0).setMode(audi2EffectId);
    
    effectActive = true;
    
    // Log the activation
    DEBUG_PRINTLN(F("Audi 2 effect activated"));
  }
  
  void stopAudi2Effect() {
    if (!effectActive) return;
    
    // Restore previous effect
    strip.getSegment(0).setMode(previousEffect);
    
    effectActive = false;
    
    // Log the deactivation
    DEBUG_PRINTLN(F("Audi 2 effect deactivated"));
  }
  
  // Reset the effect's static variables
  void resetAudi2EffectState() {
    // We need to reset the static variables in mode_audi2
    // Since we can't directly access them, we'll use a global flag
    extern bool resetAudi2Effect;
    resetAudi2Effect = true;
  }
  
  // Handle API requests
  void connected() override {
    // Add API endpoints when WiFi is connected
    server.on(F("/audi2"), HTTP_POST, [this](AsyncWebServerRequest *request) {
      startAudi2Effect();
      request->send(200, "application/json", "{\"status\":\"Audi 2 effect activated\"}");
    });
    
    server.on(F("/audi2"), HTTP_DELETE, [this](AsyncWebServerRequest *request) {
      stopAudi2Effect();
      request->send(200, "application/json", "{\"status\":\"Audi 2 effect deactivated\"}");
    });
    
    server.on(F("/audi2"), HTTP_GET, [this](AsyncWebServerRequest *request) {
      char response[200];
      snprintf(response, sizeof(response), 
              "{\"active\":%s}",
              effectActive ? "true" : "false");
      request->send(200, "application/json", response);
    });
  }
  
  uint16_t getId() override { return USERMOD_ID_UNSPECIFIED; }
};

static Audi2EffectUsermod audi2_effect;
REGISTER_USERMOD(audi2_effect);
