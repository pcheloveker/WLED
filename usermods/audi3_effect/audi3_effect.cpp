#include "wled.h"

// Global flag to reset the effect state
bool resetAudi3Effect = false;

// Audi 3 Effect: Based on the original Audi effect from wled_effects/Эффект Audi.txt
static uint16_t mode_audi3(void) {
  // Check if we need to reset the effect state
  extern bool resetAudi3Effect;
  if (resetAudi3Effect || SEGENV.call == 0) {
    SEGENV.step = 0;        // not used in new approach, but keep for compatibility
    SEGENV.aux0 = 0;        // not used in new approach, but keep for compatibility
    SEGENV.aux1 = 0;        // not used in new approach, but keep for compatibility
    resetAudi3Effect = false;
  }
  
  const uint8_t BLOCK_SIZE = 12;
  const uint8_t NUM_BLOCKS = SEGLEN / BLOCK_SIZE;
  
  // Color ~4000K (warm white) - same as in original code
  uint32_t blockColor = SEGMENT.color_from_palette(0, false, true, 0);
  if (SEGMENT.palette == 0) {
    // Custom warm white color if no palette - RGB(255, 241, 224) ~4000K
    blockColor = (255 << 16) | (241 << 8) | 224;
  }
  
  // Configuration - accelerated 2x faster than original code
  const uint8_t INITIAL_BRIGHTNESS = 120;     // 50% brightness
  
  // Use WLED timing system - calculate progress based on strip.now
  uint32_t totalDuration = 4000; // 4 seconds total (3000ms blocks + 1000ms wave)
  uint32_t elapsed = strip.now % totalDuration;
  
  if (elapsed < 3000) {
    // Phase 0: Moving blocks from right to left (first 3000ms)
    uint32_t blockProgress = elapsed * 1000 / 3000; // 0-1000ms equivalent
    
    // Calculate which block we're currently working on
    uint8_t currentBlock = (blockProgress * NUM_BLOCKS) / 1000;
    if (currentBlock >= NUM_BLOCKS) currentBlock = NUM_BLOCKS - 1;
    
    // Calculate progress within current block
    uint32_t blockStartTime = (currentBlock * 3000) / NUM_BLOCKS;
    uint32_t blockEndTime = ((currentBlock + 1) * 3000) / NUM_BLOCKS;
    uint32_t blockProgress_ms = elapsed - blockStartTime;
    uint32_t blockDuration = blockEndTime - blockStartTime;
    
    // Clear all LEDs
    SEGMENT.fadeToBlackBy(255);
    
    // Draw fixed blocks on the right
    uint16_t blockEnd = SEGLEN - (currentBlock * BLOCK_SIZE);
    for (uint16_t j = blockEnd; j < SEGLEN; j++) {
      SEGMENT.setPixelColor(j, blockColor);
    }
    
    // Draw moving block
    if (blockDuration > 0) {
      uint16_t step = (blockProgress_ms * (blockEnd - BLOCK_SIZE)) / blockDuration;
      for (uint8_t k = 0; k < BLOCK_SIZE; k++) {
        uint16_t pixelIndex = step + k;
        if (pixelIndex < SEGLEN) {
          SEGMENT.setPixelColor(pixelIndex, blockColor);
        }
      }
    }
    
  } else if (elapsed < 4000) {
    // Phase 1: Wave brightness from end to start (3000-4000ms)
    uint32_t waveProgress = elapsed - 3000; // 0-1000ms
    uint16_t waveStep = SEGLEN - 1 - (waveProgress * SEGLEN) / 1000;
    
    // Update all LEDs
    for (uint16_t j = 0; j < SEGLEN; j++) {
      if (j >= waveStep) {
        // Full brightness for LEDs >= current step
        SEGMENT.setPixelColor(j, blockColor);
      } else {
        // Dimmed brightness for LEDs < current step
        uint32_t dimmedColor = blockColor;
        uint8_t r = ((dimmedColor >> 16) & 0xFF) * INITIAL_BRIGHTNESS / 255;
        uint8_t g = ((dimmedColor >> 8) & 0xFF) * INITIAL_BRIGHTNESS / 255;
        uint8_t b = (dimmedColor & 0xFF) * INITIAL_BRIGHTNESS / 255;
        dimmedColor = (r << 16) | (g << 8) | b;
        SEGMENT.setPixelColor(j, dimmedColor);
      }
    }
    
  } else {
    // Phase 2: Final state - all LEDs at full brightness
    for (uint16_t i = 0; i < SEGLEN; i++) {
      SEGMENT.setPixelColor(i, blockColor);
    }
  }
  
  return FRAMETIME; // Use WLED's standard frame time
}

static const char _data_FX_MODE_AUDI3[] PROGMEM = "Audi 3@!;Speed;Intensity;Custom1;Custom2;";

/////////////////////
//  UserMod Class  //
/////////////////////

class Audi3EffectUsermod : public Usermod {
 private:
  bool enabled = true;
  bool buttonPressed = false;
  uint32_t lastButtonPress = 0;
  uint8_t previousEffect = 0;
  bool effectActive = false;
  uint8_t audi3EffectId = 255; // Will be set to actual ID after adding effect
  
  // Button pin configuration - using GPIO12 (D6) to avoid conflict with D3 and D5
  int buttonPin = 12; // GPIO12 (D6)
  
 public:
  void setup() override {
    // Add the Audi 3 effect and get its actual ID
    audi3EffectId = strip.addEffect(255, &mode_audi3, _data_FX_MODE_AUDI3);
    
    // Debug: print the actual effect ID
    DEBUG_PRINT(F("Audi 3 effect ID: "));
    DEBUG_PRINTLN(audi3EffectId);
    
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
      
      // Start Audi 3 effect
      startAudi3Effect();
    }
    
    // Detect button release (falling edge)
    if (!currentButtonState && buttonPressed) {
      buttonPressed = false;
      
      // Stop effect when button is released
      stopAudi3Effect();
    }
    
    // Check if effect mode changed (effect was restarted via app)
    static uint8_t lastKnownEffectMode = 255;
    uint8_t currentEffectMode = strip.getMainSegment().mode;
    if (currentEffectMode != lastKnownEffectMode) {
      // Effect mode changed
      if (currentEffectMode == audi3EffectId) {
        // Our effect is now active, reset the state
        resetAudi3EffectState();
      }
      lastKnownEffectMode = currentEffectMode;
    }
  }
  
  void startAudi3Effect() {
    if (effectActive) return; // Already active
    
    // Store current effect
    previousEffect = strip.getSegment(0).mode;
    
    // Reset the effect state before starting
    resetAudi3EffectState();
    
    // Activate Audi 3 effect using the correct ID
    strip.getSegment(0).setMode(audi3EffectId);
    
    effectActive = true;
    
    // Log the activation
    DEBUG_PRINTLN(F("Audi 3 effect activated"));
  }
  
  void stopAudi3Effect() {
    if (!effectActive) return;
    
    // Restore previous effect
    strip.getSegment(0).setMode(previousEffect);
    
    effectActive = false;
    
    // Log the deactivation
    DEBUG_PRINTLN(F("Audi 3 effect deactivated"));
  }
  
  void resetAudi3EffectState() {
    resetAudi3Effect = true;
  }
  
  // Handle API requests
  void connected() override {
    // Add API endpoints when WiFi is connected
    server.on(F("/audi3"), HTTP_POST, [this](AsyncWebServerRequest *request) {
      startAudi3Effect();
      request->send(200, "application/json", "{\"status\":\"Audi 3 effect activated\"}");
    });
    
    server.on(F("/audi3"), HTTP_DELETE, [this](AsyncWebServerRequest *request) {
      stopAudi3Effect();
      request->send(200, "application/json", "{\"status\":\"Audi 3 effect deactivated\"}");
    });
    
    server.on(F("/audi3"), HTTP_GET, [this](AsyncWebServerRequest *request) {
      char response[200];
      snprintf(response, sizeof(response), 
              "{\"active\":%s}",
              effectActive ? "true" : "false");
      request->send(200, "application/json", response);
    });
  }
  
  uint16_t getId() override { return USERMOD_ID_UNSPECIFIED; }
};

static Audi3EffectUsermod audi3_effect;
REGISTER_USERMOD(audi3_effect);
