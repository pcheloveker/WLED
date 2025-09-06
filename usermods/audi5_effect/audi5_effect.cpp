#include "wled.h"

// Global flag to reset the effect state
bool resetAudi5Effect = false;

// Simple state machine for audi5 effect
enum class Audi5State {
  INIT,
  AUDI2_CYCLE_1,
  AUDI2_CYCLE_2, 
  AUDI3_BLOCKS,
  AUDI3_WAVE,
  AUDI3_FINAL
};

// Track timing for blocks
static uint32_t blocksStartTime = 0;

// Simple async-like delay function
class AsyncDelay {
private:
  uint32_t startTime;
  uint32_t duration;
  bool active;
  
public:
  AsyncDelay() : startTime(0), duration(0), active(false) {}
  
  void start(uint32_t ms) {
    startTime = millis();
    duration = ms;
    active = true;
  }
  
  bool isComplete() {
    if (!active) return true;
    if (millis() - startTime >= duration) {
      active = false;
      return true;
    }
    return false;
  }
  
  void reset() {
    active = false;
  }
};

// Forward declarations for effect functions
void initializeAudi5Effect();
void clearAllPixels();
void resetAudi5State();
void executeAudi2Cycle(uint16_t& currentPosition, uint32_t orangeColor);
void executeAudi3Blocks(uint32_t blocksStartTime, uint32_t blockColor);
void executeAudi3Wave(uint16_t& waveStep, uint32_t blockColor);
void executeAudi3Final(uint32_t blockColor);
void robustClearStrip();

// Initialize the audi5 effect
void initializeAudi5Effect() {
  robustClearStrip();
  resetAudi5State();
}

// Clear all pixels on the segment
void clearAllPixels() {
  SEGMENT.fadeToBlackBy(255);
  for (uint16_t i = 0; i < SEGLEN; i++) {
    SEGMENT.setPixelColor(i, 0);
  }
}

// Reset all audi5 effect state variables
void resetAudi5State() {
  blocksStartTime = 0;
}

// Robust strip clearing with multiple attempts and delays
void robustClearStrip() {
  // First clear attempt
  clearAllPixels();
  strip.show();
  delay(100);
  
  // Second clear attempt
  clearAllPixels();
  strip.show();
  delay(100);
  
  // Third clear attempt
  clearAllPixels();
  strip.show();
}

// Execute audi2 cycle (orange wave from end to start)
void executeAudi2Cycle(uint16_t& currentPosition, uint32_t orangeColor) {
  if (currentPosition < SEGLEN) {
    SEGMENT.setPixelColor(currentPosition, orangeColor);
    if (currentPosition > 0) {
      SEGMENT.setPixelColor(currentPosition - 1, orangeColor);
    }
    currentPosition--;
  }
}

// Execute audi3 blocks effect (gradual filling with blocks)
void executeAudi3Blocks(uint32_t blocksStartTime, uint32_t blockColor) {
  const uint8_t BLOCK_SIZE = 12;
  const uint8_t NUM_BLOCKS = SEGLEN / BLOCK_SIZE;
  
  // Calculate elapsed time since blocks started
  uint32_t blocksElapsed = millis() - blocksStartTime;
  
  // Clear and draw blocks
  SEGMENT.fadeToBlackBy(255);
  
  // Calculate which block we're currently working on (like audi3)
  uint32_t blockProgress = blocksElapsed * 1000 / 3000; // 0-1000ms equivalent
  uint8_t currentBlock = (blockProgress * NUM_BLOCKS) / 1000;
  if (currentBlock >= NUM_BLOCKS) currentBlock = NUM_BLOCKS - 1;
  
  // Draw all completed blocks (fixed blocks on the right)
  for (uint8_t completedBlock = 0; completedBlock < currentBlock; completedBlock++) {
    uint16_t blockStart = SEGLEN - ((completedBlock + 1) * BLOCK_SIZE);
    uint16_t blockEnd = SEGLEN - (completedBlock * BLOCK_SIZE);
    for (uint16_t j = blockStart; j < blockEnd; j++) {
      SEGMENT.setPixelColor(j, blockColor);
    }
  }
  
  // Draw current moving block
  uint16_t blockEnd = SEGLEN - (currentBlock * BLOCK_SIZE);
  uint16_t blockStart = 0;
  uint16_t target = blockEnd - BLOCK_SIZE;
  
  // Calculate progress within current block (like audi3)
  uint32_t blockStartTime = (currentBlock * 3000) / NUM_BLOCKS;
  uint32_t blockEndTime = ((currentBlock + 1) * 3000) / NUM_BLOCKS;
  uint32_t blockProgress_ms = blocksElapsed - blockStartTime;
  uint32_t blockDuration = blockEndTime - blockStartTime;
  
  if (blockDuration > 0) {
    uint16_t step = (blockProgress_ms * target) / blockDuration;
    for (uint8_t k = 0; k < BLOCK_SIZE; k++) {
      uint16_t pixelIndex = blockStart + step + k;
      if (pixelIndex < SEGLEN && pixelIndex < blockEnd) {
        SEGMENT.setPixelColor(pixelIndex, blockColor);
      }
    }
  }
}

// Execute audi3 wave effect (brightness wave)
void executeAudi3Wave(uint16_t& waveStep, uint32_t blockColor) {
  if (waveStep >= 0) {
    for (uint16_t j = 0; j < SEGLEN; j++) {
      if (j >= waveStep) {
        SEGMENT.setPixelColor(j, blockColor);
      } else {
        // Dimmed brightness
        uint32_t dimmedColor = blockColor;
        uint8_t r = ((dimmedColor >> 16) & 0xFF) * 120 / 255;
        uint8_t g = ((dimmedColor >> 8) & 0xFF) * 120 / 255;
        uint8_t b = (dimmedColor & 0xFF) * 120 / 255;
        dimmedColor = (r << 16) | (g << 8) | b;
        SEGMENT.setPixelColor(j, dimmedColor);
      }
    }
    waveStep--;
  }
}

// Execute audi3 final state (all LEDs at full brightness)
void executeAudi3Final(uint32_t blockColor) {
  for (uint16_t i = 0; i < SEGLEN; i++) {
    SEGMENT.setPixelColor(i, blockColor);
  }
}

// Audi 5 Effect: Simplified with state machine and async-like delays
static uint16_t mode_audi5(void) {
  static Audi5State state = Audi5State::INIT;
  static AsyncDelay delay;
  static uint16_t currentPosition = 0;
  static uint16_t waveStep = 0;
  
  // Check if we need to reset the effect state
  extern bool resetAudi5Effect;
  if (resetAudi5Effect || SEGENV.call == 0) {
    state = Audi5State::INIT;
    delay.reset();
    currentPosition = 0;
    waveStep = 0;
    resetAudi5Effect = false;
    
    // Initialize effect
    initializeAudi5Effect();
  }
  
  // Color ~4000K (warm white)
  uint32_t blockColor = SEGMENT.color_from_palette(0, false, true, 0);
  if (SEGMENT.palette == 0) {
    blockColor = (255 << 16) | (241 << 8) | 224; // RGB(255, 241, 224) ~4000K
  }
  
  uint32_t orangeColor = (0xFF << 16) | (0x80 << 8) | 0x00; // RGB(255, 128, 0)
  
  switch (state) {
    case Audi5State::INIT:
      // Clear and start first audi2 cycle
      robustClearStrip();
      currentPosition = SEGLEN - 1; // Start from end
      delay.start(1000); // 1 second for audi2 cycle
      state = Audi5State::AUDI2_CYCLE_1;
      break;
      
    case Audi5State::AUDI2_CYCLE_1:
      // Audi2 effect - orange wave from end to start
      executeAudi2Cycle(currentPosition, orangeColor);
      
      if (delay.isComplete()) {
        // Clear and start second cycle
        robustClearStrip();
        currentPosition = SEGLEN - 1;
        delay.start(1000);
        state = Audi5State::AUDI2_CYCLE_2;
      }
      break;
      
    case Audi5State::AUDI2_CYCLE_2:
      // Second audi2 cycle
      executeAudi2Cycle(currentPosition, orangeColor);
      
      if (delay.isComplete()) {
        // Clear and start audi3 blocks
        robustClearStrip();
        blocksStartTime = millis(); // Record start time for blocks
        state = Audi5State::AUDI3_BLOCKS;
      }
      break;
      
    case Audi5State::AUDI3_BLOCKS: {
      // Audi3 blocks effect - gradual filling with blocks (like audi3)
      executeAudi3Blocks(blocksStartTime, blockColor);
      
      // Check if all blocks are completed
      uint32_t blocksElapsed = millis() - blocksStartTime;
      if (blocksElapsed >= 3000) {
        // All blocks completed, start wave phase
        waveStep = SEGLEN - 1;
        delay.start(1000); // 1 second for wave
        state = Audi5State::AUDI3_WAVE;
      }
      break;
    }
      
    case Audi5State::AUDI3_WAVE:
      // Wave brightness effect
      executeAudi3Wave(waveStep, blockColor);
      
      if (delay.isComplete()) {
        state = Audi5State::AUDI3_FINAL;
      }
      break;
      
    case Audi5State::AUDI3_FINAL:
      // Final state - all LEDs at full brightness
      executeAudi3Final(blockColor);
      // Restart after 2 seconds
      delay.start(2000);
      if (delay.isComplete()) {
        state = Audi5State::INIT;
      }
      break;
  }
  
  return FRAMETIME;
}

static const char _data_FX_MODE_AUDI5[] PROGMEM = "Audi 5@!;Speed;Intensity;Custom1;Custom2;";

/////////////////////
//  UserMod Class  //
/////////////////////

class Audi5EffectUsermod : public Usermod {
 private:
  bool enabled = true;
  bool buttonPressed = false;
  uint32_t lastButtonPress = 0;
  uint8_t previousEffect = 0;
  bool effectActive = false;
  uint8_t audi5EffectId = 255;
  
  int buttonPin = 12; // GPIO12 (D6)
  
 public:
  void setup() override {
    audi5EffectId = strip.addEffect(255, &mode_audi5, _data_FX_MODE_AUDI5);
    DEBUG_PRINT(F("Audi 5 effect ID: "));
    DEBUG_PRINTLN(audi5EffectId);
    pinMode(buttonPin, INPUT_PULLUP);
  }
  
  void loop() override {
    if (!enabled) return;
    
    bool currentButtonState = !digitalRead(buttonPin);
    
    if (currentButtonState && !buttonPressed) {
      buttonPressed = true;
      startAudi5Effect();
    }
    
    if (!currentButtonState && buttonPressed) {
      buttonPressed = false;
      stopAudi5Effect();
    }
    
    // Check if effect mode changed (effect was restarted via app)
    static uint8_t lastKnownEffectMode = 255;
    uint8_t currentEffectMode = strip.getMainSegment().mode;
    if (currentEffectMode != lastKnownEffectMode) {
      if (currentEffectMode == audi5EffectId) {
        resetAudi5EffectState();
      }
      lastKnownEffectMode = currentEffectMode;
    }
  }
  
  void startAudi5Effect() {
    if (effectActive) return;
    previousEffect = strip.getSegment(0).mode;
    resetAudi5EffectState();
    strip.getSegment(0).setMode(audi5EffectId);
    effectActive = true;
    DEBUG_PRINTLN(F("Audi 5 effect activated"));
  }
  
  void stopAudi5Effect() {
    if (!effectActive) return;
    strip.getSegment(0).setMode(previousEffect);
    effectActive = false;
    DEBUG_PRINTLN(F("Audi 5 effect deactivated"));
  }
  
  void resetAudi5EffectState() {
    resetAudi5Effect = true;
  }
  
  void connected() override {
    server.on(F("/audi5"), HTTP_POST, [this](AsyncWebServerRequest *request) {
      startAudi5Effect();
      request->send(200, "application/json", "{\"status\":\"Audi 5 effect activated\"}");
    });
    
    server.on(F("/audi5"), HTTP_DELETE, [this](AsyncWebServerRequest *request) {
      stopAudi5Effect();
      request->send(200, "application/json", "{\"status\":\"Audi 5 effect deactivated\"}");
    });
    
    server.on(F("/audi5"), HTTP_GET, [this](AsyncWebServerRequest *request) {
      char response[200];
      snprintf(response, sizeof(response), 
              "{\"active\":%s}",
              effectActive ? "true" : "false");
      request->send(200, "application/json", response);
    });
  }
  
  uint16_t getId() override { return USERMOD_ID_UNSPECIFIED; }
};

static Audi5EffectUsermod audi5_effect;
REGISTER_USERMOD(audi5_effect);
