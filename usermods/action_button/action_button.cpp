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
      // Игнорируем собственное событие
      return;
    }
    
    // Получаем текущий эффект из первого активного сегмента
    for (size_t s = 0; s < strip.getSegmentsNum(); s++) {
      const Segment& seg = strip.getSegment(s);
      if (seg.isActive()) {
        // Проверяем, что это не наш пресет "go"
        if (!isActionPresetActive()) {
          lastActiveEffect = seg.mode;
          lastActiveSpeed = seg.speed;
          lastActiveIntensity = seg.intensity;
          lastActivePalette = seg.palette;
          lastActiveColor = seg.colors[0];
          lastActiveStateOn = bri > 0;
          lastActiveBri = bri;
          
          // Состояние отслежено (логирование убрано для производительности)
        }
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
    
    // Восстанавливаем состояние с учетом расписания
    
    // Устанавливаем флаги игнорирования для следующих событий
    ignoreNextStateChange = true;
    ignoreNextPowerChange = true;
    
    if (shouldBeOn && lastActiveStateOn) {
      // Восстанавливаем предыдущее состояние
      bri = lastActiveBri;
      
      // Восстанавливаем параметры эффекта для всех сегментов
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
      
      stateChanged = true;
      
      // Состояние восстановлено (логирование убрано для производительности)
    } else {
      // Выключаем свет
      bri = 0;
      
      // Принудительно очищаем все пиксели
      strip.fill(BLACK);
      strip.show();
      
      stateChanged = true;
      
      // Свет выключен (логирование убрано для производительности)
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
        
        // Восстанавливаем состояние
        restoreStateWithSchedule();
        actionPresetActive = false;
        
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
    
    // Отслеживаем изменения состояния только если кнопка не нажата
    if (!buttonPressed) {
      trackStateChange();
      trackPowerChange();
    }
  }
  
  // Отслеживание изменений яркости (включения/выключения)
  void trackPowerChange() {
    // Игнорируем события, которые мы сами генерируем
    if (ignoreNextPowerChange) {
      ignoreNextPowerChange = false;
      // Игнорируем собственное событие
      return;
    }
    
    // Обновляем состояние включения/выключения
    bool currentStateOn = bri > 0;
    if (currentStateOn != lastActiveStateOn) {
      lastActiveStateOn = currentStateOn;
      // Состояние питания изменено (логирование убрано для производительности)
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
    
    // Проверяем и активируем пресет
    uint8_t presetId = findPresetByLabel(actionPresetLabel);
    if (presetId > 0) {
      // Устанавливаем флаги игнорирования для следующих событий
      ignoreNextStateChange = true;
      ignoreNextPowerChange = true;
      
      ::applyPreset(presetId, CALL_MODE_BUTTON);
      delay(100);
      actionPresetActive = true;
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