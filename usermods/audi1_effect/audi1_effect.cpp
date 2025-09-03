#include "wled.h"

// Global flag to reset the effect state
bool resetAudi1Effect = false;

// Audi 1 Effect: Original Audi-style block animation with wave brightness
static uint16_t mode_audi1(void) {
  static uint8_t phase = 0; // 0: moving blocks, 1: wave brightness, 2: final state
  static uint16_t step = 0;
  static uint32_t lastStep = 0;
  static uint32_t stepDelay = 0;
  static uint8_t currentBlock = 0;
  static uint16_t blockEnd = 0;
  static uint16_t blockStart = 0;
  static uint16_t target = 0;
  static uint8_t lastEffectMode = 255;
  
  // Check if we need to reset the effect state
  extern bool resetAudi1Effect;
  if (resetAudi1Effect || strip.getMainSegment().mode != lastEffectMode) {
    phase = 0;
    step = 0;
    lastStep = 0;
    stepDelay = 0;
    currentBlock = 0;
    blockEnd = SEGLEN;
    blockStart = 0;
    target = 0;
    resetAudi1Effect = false;
    lastEffectMode = strip.getMainSegment().mode;
  }
  
  const uint8_t BLOCK_SIZE = 12;
  const uint8_t NUM_BLOCKS = SEGLEN / BLOCK_SIZE;
  
  // Color ~4000K (warm white)
  uint32_t blockColor = SEGMENT.color_from_palette(0, false, true, 0);
  if (SEGMENT.palette == 0) {
    // Custom warm white color if no palette
    blockColor = (255 << 16) | (241 << 8) | 224; // RGB(255, 241, 224) ~4000K
  }
  
  // Configuration
  const uint16_t MOVE_TOTAL_DURATION = 2000;  // 2 seconds for block movement
  const uint16_t WAVE_TOTAL_DURATION = 1000;  // 1 second for wave
  const uint8_t INITIAL_BRIGHTNESS = 120;     // 50% brightness
  
  if (phase == 0) {
    // Phase 0: Moving blocks from right to left
    if (currentBlock < NUM_BLOCKS) {
      if (step == 0) {
        // Initialize this block
        blockEnd = SEGLEN - (currentBlock * BLOCK_SIZE);
        blockStart = 0;
        target = blockEnd - BLOCK_SIZE;
        
        // Calculate step delay for smooth movement
        uint16_t totalSteps = target - blockStart + 1;
        stepDelay = MOVE_TOTAL_DURATION / (NUM_BLOCKS * totalSteps);
        
        // Clear all LEDs
        SEGMENT.fadeToBlackBy(255);
      }
      
      if (strip.now - lastStep >= stepDelay) {
        // Clear previous frame
        SEGMENT.fadeToBlackBy(255);
        
        // Draw fixed blocks on the right
        for (uint16_t j = blockEnd; j < SEGLEN; j++) {
          SEGMENT.setPixelColor(j, blockColor);
        }
        
        // Draw moving block
        if (step <= target - blockStart) {
          for (uint8_t k = 0; k < BLOCK_SIZE; k++) {
            uint16_t pixelIndex = blockStart + step + k;
            if (pixelIndex < SEGLEN) {
              SEGMENT.setPixelColor(pixelIndex, blockColor);
            }
          }
        }
        
        step++;
        lastStep = strip.now;
        
        // Check if this block is complete
        if (step > target - blockStart) {
          // Move to next block
          currentBlock++;
          step = 0;
        }
      }
    } else {
      // All blocks completed, move to wave phase
      phase = 1;
      step = SEGLEN - 1;
      lastStep = strip.now;
      stepDelay = WAVE_TOTAL_DURATION / SEGLEN;
    }
    
  } else if (phase == 1) {
    // Phase 1: Wave brightness from end to start
    if (step >= 0 && strip.now - lastStep >= stepDelay) {
      // Update all LEDs
      for (uint16_t j = 0; j < SEGLEN; j++) {
        if (j >= step) {
          // Full brightness for LEDs >= current step
          SEGMENT.setPixelColor(j, blockColor);
        } else {
          // Dimmed brightness for LEDs < current step
          uint32_t dimmedColor = blockColor;
          // Reduce brightness to INITIAL_BRIGHTNESS level
          uint8_t r = ((dimmedColor >> 16) & 0xFF) * INITIAL_BRIGHTNESS / 255;
          uint8_t g = ((dimmedColor >> 8) & 0xFF) * INITIAL_BRIGHTNESS / 255;
          uint8_t b = (dimmedColor & 0xFF) * INITIAL_BRIGHTNESS / 255;
          dimmedColor = (r << 16) | (g << 8) | b;
          SEGMENT.setPixelColor(j, dimmedColor);
        }
      }
      
      step--;
      lastStep = strip.now;
      
      if (step < 0) {
        // Wave complete, move to final state
        phase = 2;
        step = 0;
      }
    }
    
  } else if (phase == 2) {
    // Phase 2: Final state - all LEDs at full brightness
    if (step == 0) {
      // Set all LEDs to full brightness
      for (uint16_t i = 0; i < SEGLEN; i++) {
        SEGMENT.setPixelColor(i, blockColor);
      }
      step = 1;
    }
    
    // Keep effect visible for a long time
    return 1000; // 1 second delay
  }
  
  return 10; // Default delay between frames
}

static const char _data_FX_MODE_AUDI1[] PROGMEM = "Audi 1@!;Speed;Intensity;Custom1;Custom2;";

/////////////////////
//  UserMod Class  //
/////////////////////

class Audi1EffectUsermod : public Usermod {
 private:
  bool enabled = true;
  bool buttonPressed = false;
  uint32_t lastButtonPress = 0;
  uint8_t previousEffect = 0;
  bool effectActive = false;
  uint8_t audi1EffectId = 255; // Will be set to actual ID after adding effect
  
  // Button pin configuration
  int buttonPin = 0; // GPIO0 (D3), can be changed
  
 public:
  void setup() override {
    // Add the Audi 1 effect and get its actual ID
    audi1EffectId = strip.addEffect(255, &mode_audi1, _data_FX_MODE_AUDI1);
    
    // Debug: print the actual effect ID
    DEBUG_PRINT(F("Audi 1 effect ID: "));
    DEBUG_PRINTLN(audi1EffectId);
    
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
      
      // Start Audi 1 effect
      startAudi1Effect();
    }
    
    // Detect button release (falling edge)
    if (!currentButtonState && buttonPressed) {
      buttonPressed = false;
      
      // Stop effect when button is released
      stopAudi1Effect();
    }
    
    // Check if effect mode changed (effect was restarted via app)
    static uint8_t lastKnownEffectMode = 255;
    uint8_t currentEffectMode = strip.getMainSegment().mode;
    if (currentEffectMode != lastKnownEffectMode) {
      // Effect mode changed
      if (currentEffectMode == audi1EffectId) {
        // Our effect is now active, reset the state
        resetAudi1EffectState();
      }
      lastKnownEffectMode = currentEffectMode;
    }
  }
  
  void startAudi1Effect() {
    if (effectActive) return; // Already active
    
    // Store current effect
    previousEffect = strip.getSegment(0).mode;
    
    // Reset the effect state before starting
    resetAudi1EffectState();
    
    // Activate Audi 1 effect using the correct ID
    strip.getSegment(0).setMode(audi1EffectId);
    
    effectActive = true;
    
    // Log the activation
    DEBUG_PRINTLN(F("Audi 1 effect activated"));
  }
  
  void stopAudi1Effect() {
    if (!effectActive) return;
    
    // Restore previous effect
    strip.getSegment(0).setMode(previousEffect);
    
    effectActive = false;
    
    // Log the deactivation
    DEBUG_PRINTLN(F("Audi 1 effect deactivated"));
  }
  
  void resetAudi1EffectState() {
    resetAudi1Effect = true;
  }
  
  // Handle API requests
  void connected() override {
    // Add API endpoints when WiFi is connected
    server.on(F("/audi1"), HTTP_POST, [this](AsyncWebServerRequest *request) {
      startAudi1Effect();
      request->send(200, "application/json", "{\"status\":\"Audi 1 effect activated\"}");
    });
    
    server.on(F("/audi1"), HTTP_DELETE, [this](AsyncWebServerRequest *request) {
      stopAudi1Effect();
      request->send(200, "application/json", "{\"status\":\"Audi 1 effect deactivated\"}");
    });
    
    server.on(F("/audi1"), HTTP_GET, [this](AsyncWebServerRequest *request) {
      char response[200];
      snprintf(response, sizeof(response), 
              "{\"active\":%s}",
              effectActive ? "true" : "false");
      request->send(200, "application/json", response);
    });
  }
  
  uint16_t getId() override { return USERMOD_ID_UNSPECIFIED; }
};

static Audi1EffectUsermod audi1_effect;
REGISTER_USERMOD(audi1_effect);
