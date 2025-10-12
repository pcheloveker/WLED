#include "wled.h"

// Система событий для кнопки
enum class ActionButtonEvent {
  NONE,
  BUTTON_PRESSED,
  BUTTON_RELEASED
};

// Глобальные переменные для событий
static ActionButtonEvent lastButtonEvent = ActionButtonEvent::NONE;

// Функции для работы с событиями
void emitButtonEvent(ActionButtonEvent event) {
  lastButtonEvent = event;
}

ActionButtonEvent getLastButtonEvent() {
  return lastButtonEvent;
}

void clearButtonEvent() {
  lastButtonEvent = ActionButtonEvent::NONE;
}

class ActionButtonUsermod : public Usermod {
private:
  bool enabled = true;
  bool lastButtonState = false;
  uint32_t lastButtonPress = 0;
  uint32_t debounceDelay = 50;
  bool actionPresetActive = false;
  uint32_t startupDelay = 0;
  const uint32_t startupDelayMs = 10000; // 10 секунд задержки после загрузки
  
  int buttonPin = 5;
  const char* actionPresetLabel = "go";
  
  // Отслеживание последнего активного эффекта
  uint8_t lastActiveEffect = 0;
  uint8_t lastActiveSpeed = 128;
  uint8_t lastActiveIntensity = 128;
  uint8_t lastActivePalette = 0;
  uint32_t lastActiveColor = 0xFFFFFF;
  bool lastActiveStateOn = false;
  uint8_t lastActiveBri = 0;
  uint8_t lastActiveBriWhenOn = 128; // Яркость когда лента была включена
  
  // Отслеживание смены пресетов по расписанию
  uint8_t lastTrackedPreset = 0;
  uint8_t lastCallMode = 0;
  uint32_t lastPresetActivationTime = 0; // Время последней активации нашего пресета
  
  // Состояние кнопки
  bool buttonPressed = false;
  uint32_t buttonPressTime = 0;
  
  // Флаги для игнорирования собственных событий
  bool ignoreNextStateChange = false;
  bool ignoreNextPowerChange = false;
  
  String getTimestamp() {
    return String(millis() / 1000);
  }
  
  // Отслеживание изменений состояния WLED
  void trackStateChange() {
    // Игнорируем события, которые мы сами генерируем
    if (ignoreNextStateChange) {
      ignoreNextStateChange = false;
      Serial.printf("%s: Ignoring state change (our own event)\n", getTimestamp().c_str());
      return;
    }
    
    // Получаем текущий эффект из первого активного сегмента
    for (size_t s = 0; s < strip.getSegmentsNum(); s++) {
      const Segment& seg = strip.getSegment(s);
      if (seg.isActive()) {
        // Если пресет НЕ активен - сохраняем состояние как обычно
        if (!isActionPresetActive()) {
          lastActiveEffect = seg.mode;
          lastActiveSpeed = seg.speed;
          lastActiveIntensity = seg.intensity;
          lastActivePalette = seg.palette;
          lastActiveColor = seg.colors[0];
          lastActiveStateOn = bri > 0;
          lastActiveBri = bri;
          
          // Сохраняем яркость когда лента была включена
          if (bri > 0) {
            lastActiveBriWhenOn = bri;
          }
          
          Serial.printf("%s: Tracked state: on=%s, bri=%d, effect=%d\n",
                        getTimestamp().c_str(), lastActiveStateOn ? "true" : "false",
                        lastActiveBri, lastActiveEffect);
        }
        // Если пресет "go" активен, но currentPreset изменился (внешнее событие)
        // это означает что расписание переключило пресет - НЕ игнорируем!
        // Обработка будет в trackPresetChange()
        break;
      }
    }
  }
  
  // Проверяем, активен ли пресет "go"
  bool isActionPresetActive() {
    return actionPresetActive;
  }
  
  // Проверяем, должно ли лента быть включена по расписанию
  bool shouldBeOnBySchedule() {
    if (!ntpConnected || (sunrise == 0 && sunset == 0)) {
      return true; // Если нет расписания, считаем что должно быть включено
    }
    
    time_t now = time(nullptr);
    struct tm* timeinfo = localtime(&now);
    uint32_t currentTime = timeinfo->tm_hour * 60 + timeinfo->tm_min;
    
    if (sunrise != 0 && sunset != 0) {
      if (sunrise < sunset) {
        return (currentTime >= sunrise && currentTime < sunset);
      } else {
        return (currentTime >= sunrise || currentTime < sunset);
      }
    } else if (sunrise != 0) {
      return (currentTime >= sunrise);
    } else if (sunset != 0) {
      return (currentTime < sunset);
    }
    
    return true;
  }
  
  // Восстановление состояния с учетом расписания
  void restoreStateWithSchedule() {
    bool shouldBeOn = shouldBeOnBySchedule();
    
    Serial.printf("%s: Restore: shouldBeOn=%s, lastActiveStateOn=%s\n", 
                  getTimestamp().c_str(), shouldBeOn ? "true" : "false", 
                  lastActiveStateOn ? "true" : "false");
    
    // Устанавливаем флаги игнорирования для следующих событий
    ignoreNextStateChange = true;
    ignoreNextPowerChange = true;
    
    // ВСЕГДА восстанавливаем правильный эффект (который должен быть)
    for (size_t s = 0; s < strip.getSegmentsNum(); s++) {
      Segment& seg = strip.getSegment(s);
      if (seg.isActive()) {
        seg.setMode(lastActiveEffect);
        seg.speed = lastActiveSpeed;
        seg.intensity = lastActiveIntensity;
        seg.setPalette(lastActivePalette);
        seg.setColor(0, lastActiveColor);
      }
    }
    
    // Теперь решаем - включена лента или выключена
    if (shouldBeOn && lastActiveStateOn) {
      // Лента ДОЛЖНА быть включена
      bri = lastActiveBriWhenOn;
      stateChanged = true;
      Serial.printf("%s: Restored state ON: effect=%d, bri=%d\n", 
                    getTimestamp().c_str(), lastActiveEffect, bri);
    } else {
      // Лента ДОЛЖНА быть выключена (но эффект уже восстановлен)
      if (bri != 0) {
        briLast = bri;  // Сохраняем текущую яркость
        bri = 0;        // Устанавливаем яркость в 0
        stateChanged = true;
      }
      Serial.printf("%s: Restored state OFF: effect=%d (but powered off)\n", 
                    getTimestamp().c_str(), lastActiveEffect);
    }
  }
  
  // Обработка событий кнопки
  void handleButtonEvents() {
    ActionButtonEvent event = getLastButtonEvent();
    
    switch (event) {
      case ActionButtonEvent::BUTTON_PRESSED:
        Serial.printf("%s: EVENT: Button pressed\n", getTimestamp().c_str());
        activateActionPreset();
        clearButtonEvent();
        break;
        
      case ActionButtonEvent::BUTTON_RELEASED:
        Serial.printf("%s: EVENT: Button released\n", getTimestamp().c_str());
        
        Serial.printf("%s: Restoring previous state\n", getTimestamp().c_str());
        restoreStateWithSchedule();
        actionPresetActive = false;
        
        // Сбрасываем отслеживание пресета, так как возвращаемся к эффекту, а не пресету
        lastTrackedPreset = 0;
        
        clearButtonEvent();
        break;
        
      case ActionButtonEvent::NONE:
        // Нет событий для обработки
        break;
    }
  }
  
  
  // Переопределяем onStateChange для отслеживания изменений
  void onStateChange(uint8_t mode) override {
    if (!enabled) return;
    
    // Сохраняем режим вызова для отслеживания
    lastCallMode = mode;
    
    // Всегда отслеживаем изменения состояния
    trackStateChange();
    trackPowerChange();
    trackPresetChange();
  }
  
  // Отслеживание изменений яркости (включения/выключения)
  void trackPowerChange() {
    // Игнорируем события, которые мы сами генерируем
    if (ignoreNextPowerChange) {
      ignoreNextPowerChange = false;
      Serial.printf("%s: Ignoring power change (our own event)\n", getTimestamp().c_str());
      return;
    }
    
    // Отслеживаем изменения состояния включения/выключения ВСЕГДА
    // Это важно для отслеживания внешних изменений (расписание) даже когда кнопка нажата
    bool currentStateOn = bri > 0;
    if (currentStateOn != lastActiveStateOn) {
      lastActiveStateOn = currentStateOn;
      
      if (buttonPressed || actionPresetActive) {
        Serial.printf("%s: EXTERNAL power change while button pressed: %s\n", 
                      getTimestamp().c_str(), currentStateOn ? "ON" : "OFF");
      } else {
        Serial.printf("%s: Power state changed: %s\n", getTimestamp().c_str(), 
                      currentStateOn ? "ON" : "OFF");
      }
      
      // Обновляем яркость для правильного восстановления
      if (currentStateOn && bri > 0) {
        lastActiveBriWhenOn = bri;
      }
    }
  }
  
  // Отслеживание смены пресетов (включая time-controlled presets)
  void trackPresetChange() {
    // Проверяем, изменился ли текущий пресет
    if (currentPreset != lastTrackedPreset) {
      // Игнорируем изменения в течение 500мс после активации нашего пресета
      // Это защита от ложных срабатываний при активации пресета "go"
      uint32_t timeSinceOurActivation = millis() - lastPresetActivationTime;
      if (timeSinceOurActivation < 500) {
        Serial.printf("%s: Ignoring preset change (too soon after our activation: %dms)\n", 
                      getTimestamp().c_str(), timeSinceOurActivation);
        lastTrackedPreset = currentPreset;
        return;
      }
      
      // Получаем текущее время
      time_t now = time(nullptr);
      struct tm* timeinfo = localtime(&now);
      char timeStr[64];  // Увеличен размер буфера для устранения предупреждения компилятора
      snprintf(timeStr, sizeof(timeStr), "%04d-%02d-%02d %02d:%02d:%02d",
               timeinfo->tm_year + 1900, timeinfo->tm_mon + 1, timeinfo->tm_mday,
               timeinfo->tm_hour, timeinfo->tm_min, timeinfo->tm_sec);
      
      // Определяем источник смены пресета
      const char* source = "Unknown";
      switch(lastCallMode) {
        case 0: source = "INIT"; break;
        case 1: source = "Direct Change"; break;
        case 2: source = "Button"; break;
        case 3: source = "Notification (UDP/DMX)"; break;
        case 4: source = "Nightlight"; break;
        case 5: source = "Timer/Schedule"; break; // CALL_MODE_NO_NOTIFY - используется для таймеров
        case 7: source = "Hue"; break;
        case 10: source = "Alexa"; break;
        case 12: source = "Button Preset"; break;
        default: source = "Other"; break;
      }
      
      // Логируем событие смены пресета
      Serial.printf("%s: ====== PRESET CHANGE DETECTED ======\n", getTimestamp().c_str());
      Serial.printf("%s: Time: %s\n", getTimestamp().c_str(), timeStr);
      Serial.printf("%s: Previous preset: %d\n", getTimestamp().c_str(), lastTrackedPreset);
      Serial.printf("%s: New preset: %d\n", getTimestamp().c_str(), currentPreset);
      Serial.printf("%s: Call mode: %d\n", getTimestamp().c_str(), lastCallMode);
      Serial.printf("%s: Source: %s\n", getTimestamp().c_str(), source);
      
      // ВАЖНО: Если кнопка нажата и пресет изменился - это ВНЕШНЕЕ событие
      // (например, расписание переключило пресет пока кнопка была нажата)
      if (buttonPressed || actionPresetActive) {
        Serial.printf("%s: EXTERNAL preset change while button pressed!\n", getTimestamp().c_str());
        Serial.printf("%s: Updating target state from new preset\n", getTimestamp().c_str());
        
        // Извлекаем параметры нового пресета, который уже применен к ленте
        for (size_t s = 0; s < strip.getSegmentsNum(); s++) {
          const Segment& seg = strip.getSegment(s);
          if (seg.isActive()) {
            lastActiveEffect = seg.mode;
            lastActiveSpeed = seg.speed;
            lastActiveIntensity = seg.intensity;
            lastActivePalette = seg.palette;
            lastActiveColor = seg.colors[0];
            lastActiveStateOn = bri > 0;
            lastActiveBri = bri;
            
            if (bri > 0) {
              lastActiveBriWhenOn = bri;
            }
            
            Serial.printf("%s: Updated target: on=%s, bri=%d, effect=%d\n",
                          getTimestamp().c_str(), lastActiveStateOn ? "true" : "false",
                          lastActiveBri, lastActiveEffect);
            break;
          }
        }
      }
      
      Serial.printf("%s: =====================================\n", getTimestamp().c_str());
      
      lastTrackedPreset = currentPreset;
    }
  }
  
  
  uint8_t findPresetByLabel(const char* label) {
    if (!label || strlen(label) == 0) return 0;
    
    // Поиск пресета по Quick Load Label
    for (uint8_t i = 1; i <= 250; i++) {
      if (!requestJSONBufferLock(19)) continue;
      
      if (readObjectFromFileUsingId(getPresetsFileName(), i, pDoc)) {
        JsonObject preset = pDoc->as<JsonObject>();
        if (preset["ql"].is<const char*>()) {
          const char* ql = preset["ql"];
          if (ql && strcmp(ql, label) == 0) {
            releaseJSONBufferLock();
            return i;
          }
        }
      }
      releaseJSONBufferLock();
    }
    return 0;
  }
  
  
  void activateActionPreset() {
    if (actionPresetActive) return;
    
    // Сохраняем текущее состояние питания ПЕРЕД активацией пресета
    bool wasOnBeforePreset = bri > 0;
    Serial.printf("%s: Saving power state before preset: %s (bri=%d)\n", getTimestamp().c_str(), 
                  wasOnBeforePreset ? "ON" : "OFF", bri);
    
    // Проверяем и активируем пресет
    uint8_t presetId = findPresetByLabel(actionPresetLabel);
    if (presetId > 0) {
      Serial.printf("%s: Activating preset %d\n", getTimestamp().c_str(), presetId);
      
      // Устанавливаем флаги игнорирования для следующих событий
      ignoreNextStateChange = true;
      ignoreNextPowerChange = true;
      
      ::applyPreset(presetId, CALL_MODE_BUTTON);
      delay(100);
      actionPresetActive = true;
      
      // Запоминаем время активации и текущий пресет
      lastPresetActivationTime = millis();
      lastTrackedPreset = currentPreset;
      
      // Сохраняем состояние питания, которое было ДО активации пресета
      lastActiveStateOn = wasOnBeforePreset;
      Serial.printf("%s: Preset activated, saved power state: %s\n", getTimestamp().c_str(), 
                    lastActiveStateOn ? "ON" : "OFF");
    } else {
      Serial.printf("%s: ERROR: Preset '%s' not found\n", getTimestamp().c_str(), actionPresetLabel);
    }
  }
  
public:
  void setup() override {
    pinMode(buttonPin, INPUT_PULLUP);
    pinMode(LED_BUILTIN, OUTPUT);
    digitalWrite(LED_BUILTIN, HIGH);
    
    // Инициализируем задержку запуска
    startupDelay = millis();
    
    // Инициализируем состояние кнопки при загрузке
    lastButtonState = digitalRead(buttonPin) == LOW;
    
    Serial.printf("%s: Action Button initialized - GPIO%d\n", getTimestamp().c_str(), buttonPin);
  }
  
  void loop() override {
    if (!enabled) return;
    
    // Проверяем задержку запуска
    if (millis() - startupDelay < startupDelayMs) {
      return; // Не обрабатываем кнопку в течение первых 10 секунд
    }
    
    // Обрабатываем события кнопки
    handleButtonEvents();
    
    bool currentButtonState = digitalRead(buttonPin) == LOW;
    uint32_t currentTime = millis();
    
    
    if (currentTime - lastButtonPress < debounceDelay) {
      return;
    }
    
    
    // Испускаем события при изменении состояния кнопки
    if (currentButtonState && !lastButtonState) {
      lastButtonPress = currentTime;
      buttonPressed = true;
      buttonPressTime = currentTime;
      digitalWrite(LED_BUILTIN, LOW);
      
      // Испускаем событие нажатия
      emitButtonEvent(ActionButtonEvent::BUTTON_PRESSED);
    }
    
    if (!currentButtonState && lastButtonState) {
      lastButtonPress = currentTime;
      buttonPressed = false;
      digitalWrite(LED_BUILTIN, HIGH);
      
      // Испускаем событие отпускания
      emitButtonEvent(ActionButtonEvent::BUTTON_RELEASED);
    }
    
    lastButtonState = currentButtonState;
  }
  
  void connected() override {
    // API эндпоинты удалены - больше не нужны для отладки
  }
  
  uint16_t getId() override { 
    return USERMOD_ID_UNSPECIFIED; 
  }
};

static ActionButtonUsermod action_button;
REGISTER_USERMOD(action_button);