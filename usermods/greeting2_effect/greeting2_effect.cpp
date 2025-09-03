#include "wled.h"

// Greeting 2 Effect: Development from scratch
// Stage 1: Simple white fill from start to end in 500ms
static uint16_t mode_greeting2(void) {
  // Static variables to maintain state between calls
  static uint8_t currentBatch = 0;
  static uint32_t batchStartTime = 0;
  static uint32_t lastStep = 0;
  static uint8_t cycleCount = 0; // Count completed cycles
  
  // Check if we need to reset the effect state
  extern bool resetGreeting2Effect;
  if (resetGreeting2Effect) {
    currentBatch = 0;
    batchStartTime = 0;
    lastStep = 0;
    cycleCount = 0;
    resetGreeting2Effect = false; // Clear the reset flag
  }
  
  // Check if effect mode changed (effect was restarted)
  static uint8_t lastEffectMode = 255; // Track effect mode changes
  uint8_t currentEffectMode = strip.getMainSegment().mode;
  if (currentEffectMode != lastEffectMode) {
    // Effect mode changed, reset everything
    currentBatch = 0;
    batchStartTime = 0;
    lastStep = 0;
    cycleCount = 0;
    lastEffectMode = currentEffectMode;
  }
  
  // Configuration for batch lighting
  const uint8_t BATCH_SIZE = 12; // LEDs per batch (120 LEDs / 10 batches)
  const uint8_t TOTAL_BATCHES = SEGLEN / BATCH_SIZE; // 10 batches total
  const uint8_t MAX_CYCLES = 2; // Effect runs only 2 times
  const uint16_t BATCH_FADE_TIME = 75; // 75ms to fade from dim to bright
  
  // Calculate timing: update every 10ms for smooth animation
  const uint16_t delayPerFrame = 10;
  
  // Check if it's time to update
  if (strip.now - lastStep >= delayPerFrame) {
    
    // Check if we should stop the effect
    if (cycleCount >= MAX_CYCLES) {
      // Effect completed, turn off all LEDs
      SEGMENT.fadeToBlackBy(255);
      return 0;
    }
    
    if (currentBatch < TOTAL_BATCHES) {
      // Calculate time since this batch started
      uint32_t timeInBatch = strip.now - batchStartTime;
      
      // Calculate brightness for current batch (1 to 255)
      uint8_t brightness = 1; // Start at minimum brightness
      
      if (timeInBatch < BATCH_FADE_TIME) {
        // Fade from 1 to 255 over BATCH_FADE_TIME
        brightness = 1 + ((timeInBatch * 254) / BATCH_FADE_TIME);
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
      
      // Check if current batch is complete (reached full brightness)
      if (timeInBatch >= BATCH_FADE_TIME) {
        // Move to next batch
        currentBatch++;
        batchStartTime = strip.now; // Start timing for next batch
      }
      
    } else {
      // All batches completed, start next cycle
      currentBatch = 0;
      batchStartTime = strip.now;
      cycleCount++; // Increment cycle counter
      
      // Clear all LEDs for next cycle
      SEGMENT.fadeToBlackBy(255);
    }
    
    lastStep = strip.now;
  }
  
  // Return 0 to avoid additional delays - timing is controlled by delayPerFrame
  return 0;
}

// Global variables for the effect
bool resetGreeting2Effect = false; // Flag to reset effect state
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
    
    // Check if effect mode changed (effect was restarted via app)
    static uint8_t lastKnownEffectMode = 255;
    uint8_t currentEffectMode = strip.getMainSegment().mode;
    if (currentEffectMode != lastKnownEffectMode) {
      // Effect mode changed
      if (currentEffectMode == greeting2EffectId) {
        // Our effect is now active, reset the state
        resetGreeting2EffectState();
      }
      lastKnownEffectMode = currentEffectMode;
    }
  }
  
  void startGreeting2Effect() {
    if (effectActive) return; // Already active
    
    // Store current effect
    previousEffect = strip.getSegment(0).mode;
    
    // Activate Greeting 2 effect using the correct ID
    strip.getSegment(0).setMode(greeting2EffectId);
    
    effectActive = true;
    
    // Reset effect state when starting
    resetGreeting2EffectState();
    
    // Log the activation
    DEBUG_PRINTLN(F("Greeting 2 effect activated"));
  }
  
  // Reset the effect's static variables
  void resetGreeting2EffectState() {
    // We need to reset the static variables in mode_greeting2
    // Since we can't directly access them, we'll use a global flag
    extern bool resetGreeting2Effect;
    resetGreeting2Effect = true;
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
