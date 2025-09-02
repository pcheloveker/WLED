#include "wled.h"

// Greeting 2 Effect: Development from scratch
// Stage 1: Simple white fill from start to end in 500ms
static uint16_t mode_greeting2(void) {
  static uint16_t currentLED = 0;
  static uint32_t lastStep = 0;
  
  // Configuration for batch lighting
  const uint8_t BATCH_SIZE = 12; // LEDs per batch
  const uint16_t BATCH_FADE_TIME = 300; // 100ms to fade from dim to bright
  
  // Calculate timing: batch lighting with fade
  const uint16_t delayPerBatch = 50; // 50ms between batches
  
  // Check if it's time to move to next batch
  if (strip.now - lastStep >= delayPerBatch) {
    // Calculate current batch
    uint8_t currentBatch = currentLED / BATCH_SIZE;
    
    if (currentLED < SEGLEN) {
      // Calculate fade progress within current batch (0 to 255)
      uint32_t fadeStartTime = strip.now - (currentBatch * delayPerBatch);
      uint8_t brightness = 0;
      
      if (fadeStartTime < BATCH_FADE_TIME) {
        // Fade from dim to bright over 100ms
        brightness = (fadeStartTime * 255) / BATCH_FADE_TIME;
      } else {
        // Keep at full brightness
        brightness = 255;
      }
      
      // Create orange color with current brightness
      uint8_t r = (0xFF * brightness) / 255; // Red component
      uint8_t g = (0x80 * brightness) / 255; // Green component (half of red for orange)
      uint8_t b = 0x00; // No blue component
      
      uint32_t currentColor = (r << 16) | (g << 8) | b; // RGB to uint32
      
      // Light up all LEDs in current batch with same brightness
      uint16_t batchStart = currentBatch * BATCH_SIZE;
      for (uint8_t i = 0; i < BATCH_SIZE && (batchStart + i) < SEGLEN; i++) {
        SEGMENT.setPixelColor(batchStart + i, currentColor);
      }
      
      currentLED += BATCH_SIZE; // Move to next batch
      lastStep = strip.now;
    } else {
      // All LEDs filled, restart
      currentLED = 0;
      SEGMENT.fadeToBlackBy(255); // Clear all
      lastStep = strip.now;
    }
  }
  
  // Return 0 to avoid additional delays - timing is controlled by delayPerBatch
  return 0;
}

static const char _data_FX_MODE_GREETING2[] PROGMEM = "AAA Greeting 2@!;Speed;Intensity;Custom1;Custom2;";

/////////////////////
//  UserMod Class  //
/////////////////////

class Greeting2EffectUsermod : public Usermod {
 private:
  bool enabled = true;
  bool buttonPressed = false;
  uint32_t lastButtonPress = 0;
  uint8_t previousEffect = 0;
  bool effectActive = false;
  uint8_t greeting2EffectId = 255; // Will be set to actual ID after adding effect
  
  // Button pin configuration - using GPIO14 (D5) to avoid conflict with D3
  int buttonPin = 14; // GPIO14 (D5)
  
 public:
  void setup() override {
    // Add the Greeting 2 effect and get its actual ID
    greeting2EffectId = strip.addEffect(255, &mode_greeting2, _data_FX_MODE_GREETING2);
    
    // Debug: print the actual effect ID
    DEBUG_PRINT(F("Greeting 2 effect ID: "));
    DEBUG_PRINTLN(greeting2EffectId);
    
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
      
      // Start Greeting 2 effect
      startGreeting2Effect();
    }
    
    // Detect button release (falling edge)
    if (!currentButtonState && buttonPressed) {
      buttonPressed = false;
      
      // Stop effect when button is released
      stopGreeting2Effect();
    }
  }
  
  void startGreeting2Effect() {
    if (effectActive) return; // Already active
    
    // Store current effect
    previousEffect = strip.getSegment(0).mode;
    
    // Activate Greeting 2 effect using the correct ID
    strip.getSegment(0).setMode(greeting2EffectId);
    
    effectActive = true;
    
    // Log the activation
    DEBUG_PRINTLN(F("Greeting 2 effect activated"));
  }
  
  void stopGreeting2Effect() {
    if (!effectActive) return;
    
    // Restore previous effect
    strip.getSegment(0).setMode(previousEffect);
    
    effectActive = false;
    
    // Log the deactivation
    DEBUG_PRINTLN(F("Greeting 2 effect deactivated"));
  }
  
  // Handle API requests
  void connected() override {
    // Add API endpoints when WiFi is connected
    server.on(F("/greeting2"), HTTP_POST, [this](AsyncWebServerRequest *request) {
      startGreeting2Effect();
      request->send(200, "application/json", "{\"status\":\"Greeting 2 effect activated\"}");
    });
    
    server.on(F("/greeting2"), HTTP_DELETE, [this](AsyncWebServerRequest *request) {
      stopGreeting2Effect();
      request->send(200, "application/json", "{\"status\":\"Greeting 2 effect deactivated\"}");
    });
    
    server.on(F("/greeting2"), HTTP_GET, [this](AsyncWebServerRequest *request) {
      char response[200];
      snprintf(response, sizeof(response), 
              "{\"active\":%s}",
              effectActive ? "true" : "false");
      request->send(200, "application/json", response);
    });
  }
  
  uint16_t getId() override { return USERMOD_ID_UNSPECIFIED; }
};

static Greeting2EffectUsermod greeting2_effect;
REGISTER_USERMOD(greeting2_effect);
