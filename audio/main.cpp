/* CSCE491 Michael Stewart & Haley Lind 
 * Project 4 - Audio & LED control w/ PWM
 * 
*/


#include <stdint.h> // UINT32
#include <Arduino.h> //REGSETBIT
#include <math.h> // mathematics

#if __has_include("array.h")
  #include "array.h"
  #define AUDIO_FILE_RECEIVED 1
#else
  #define AUDIO_FILE_RECEIVED 0
#endif

// in this lab, All register addresses must be named using #define, e.g.
#define REG_WRITE(addr, val) (*(volatile uint32_t *)(addr) = (uint32_t)(val))
#define REG_READ(addr)       (*(volatile uint32_t *)(addr))
#define REG_SET_BIT(addr, mask) REG_WRITE((addr), REG_READ(addr) | (uint32_t)(mask))
#define REG_CLR_BIT(addr, mask) REG_WRITE((addr), REG_READ(addr) & ~(uint32_t)(mask))

#define LEDC_TIMER0_CONF_REG 0x600190A0 // set reference clock, divider, and duty cycle width register address purpose
#define LEDC_CONF_REG 0x600190D0 //Enables and selects LEDC clock
#define LEDC_CH0_CONF0_REG 0x60019000 //idle value, enable, select timer
#define LEDC_CH0_CONF1_REG 0x6001900C //commits configuration changes
#define LEDC_CH0_DUTY_REG 0x60019008 // duty cycle
#define LEDC_INT_RAW_REG 0x600190C0 //interrupt status
#define LEDC_INT_CLR_REG 0x600190CC //clear interrupt
#define GPIO_FUNC14_OUT_SEL_CFG_REG 0x6000458C
#define GPIO_FUNC33_OUT_SEL_CFG_REG 0x600045D8
#define AUDIO_PIN 33 // CORRECT! 
#define LED_PIN 14 // CORRECT!
#define PWM_CHANNEL 0 // Channel 0 select
#define PWM_RES_BITS 8 // channel 8 select
#define AUDIO_PWM_CARRIER_HZ 80000U // ideal for PWM carrier (HZ)
// global registers for setup_RMT that allow the RMT peripheral to be enabled and taken out of reset.
#define SYSTEM_PERIP_CLK_EN0_REG 0x600C0018 // turns on RMT (lab steup says 0x0018... I'm confused) #TODO
#define SYSTEM_PERIP_RST_EN0_REG 0x600C0020 // disable reset
// are used to configure RMT-specific settings 
#define RMT_SYS_CONF_REG  0x600160C0 // enable RMT 
#define RMT_CH0_CONF0_REG 0x60016020 // set clock divider, disable carrier

#define SYSTEM_RMT_CLK_EN (1u << 9)
#define SYSTEM_RMT_RST (1u << 9)
#define SYSTEM_LEDC_CLK_EN (1u << 11)
#define SYSTEM_LEDC_RST (1u << 11)

#define LEDC_CLK_EN_BIT (1u << 31)
#define LEDC_APB_CLK_SEL_BIT (1u << 0)
#define LEDC_TIMER0_PARA_UP (1u << 25)
#define LEDC_SIG_OUT_EN_CH0 (1u << 2)
#define LEDC_PARA_UP_CH0 (1u << 4)
#define LEDC_DUTY_START_CH0 (1u << 31)
#define LEDC_TIMER0_OVF_INT_CLR (1u << 0)

#define RMT_APB_FIFO_MASK (1u << 0)
#define RMT_MEM_CLK_FORCE_ON (1u << 1)
#define RMT_SCLK_DIV_NUM_SHIFT 8
#define RMT_SCLK_DIV_NUM_MASK (0xFFu << RMT_SCLK_DIV_NUM_SHIFT)
#define RMT_CLK_EN (1u << 31)
#define RMT_DIV_CNT_CH0_SHIFT 8
#define RMT_DIV_CNT_CH0_MASK (0xFFu << RMT_DIV_CNT_CH0_SHIFT)
#define RMT_IDLE_OUT_LV_CH0 (1u << 18)
#define RMT_IDLE_OUT_EN_CH0 (1u << 19)
#define RMT_CARRIER_EN_CH0 (1u << 20)
#define RMT_CONF_UPDATE_CH0 (1u << 24)

#define GPIO_MATRIX_OUT_LEDC 73u
#define GPIO_MATRIX_OUT_RMT 81u
#define GPIO_FUNC_OUT_SEL_MASK 0x1FFu
#define GPIO_FUNC_OEN_INV_SEL (1u << 9)
#define GPIO_FUNC_OEN_SEL (1u << 10)

#define NUM_LEDS 100 // 10x10 array to iterate through
#define SPEAKER_TEST_HZ 700.0f
#define SPEAKER_TEST_MS 150U
#define LED_UPDATE_HZ 100U
#define MIN_AUDIO_LEVEL 0.02f
#define PEAK_DECAY_PER_FRAME 2
#define LED_BRIGHTNESS_SCALE 28U // don't go up beyond 50 if you want your eyes to stay

#if AUDIO_FILE_RECEIVED
#define AUDIO_SAMPLE_RATE sampleRate
#else
#define AUDIO_SAMPLE_RATE 16000 // alex said 1600 is ideal
#endif

////////////////////// function prototypes ////////////////////////////////
static uint32_t g_audioSamplePeriodUs;  // static so no share between files
static rmt_data_t g_ledEncodedFrame[NUM_LEDS * 24];
/* required by lab sheet */
void setup_RMT(); 
void setup_LEDC(); 
void update_PWM(uint8_t pwmValue); 
void transmit_led_signals();
/* ********************* */
void play_sound_once(float toneFrequencyHz, uint32_t toneDurationMs);
void play_audio_file();
void stop_sound();
void build_single_led_pattern(uint32_t targetLedIndex, uint32_t rgbColor);
void build_meter_led_pattern(uint32_t activeLedCount, uint32_t meterColor, uint32_t peakLedIndex);
void clear_led_strip();
uint32_t pack_rgb(uint8_t redValue, uint8_t greenValue, uint8_t blueValue);
uint32_t color_wheel(uint8_t wheelPosition);
uint32_t compute_level_color(float normalizedAudioLevel);
uint8_t apply_brightness_limit(uint8_t rawChannelValue);
void encode_rgb_to_rmt(uint32_t rgbColor, rmt_data_t *encodedOutput);
void run_startup_test();
float convert_sample_to_level(uint8_t audioSample);
////////////////////////////////////////////////////////////////

static void connect_gpio_output(uint32_t regAddr, uint32_t funcSel) {
  uint32_t registerValue = 0U;
  registerValue &= ~GPIO_FUNC_OEN_INV_SEL;
  registerValue &= ~GPIO_FUNC_OEN_SEL;
  registerValue |= (funcSel & GPIO_FUNC_OUT_SEL_MASK);
  REG_WRITE(regAddr, registerValue);
}

//////////////////// SET UP AND LOOP FUNCTIONS //////////////////////////
void setup() {
  Serial.begin(115200);
  delay(500);

  g_audioSamplePeriodUs = 1000000UL / AUDIO_SAMPLE_RATE;

  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, LOW);
 
  setup_LEDC(); // required
  setup_RMT(); // required

  Serial.println("[SETUP STAGE] speaker + LED hardware test starting");
  run_startup_test();

  #if AUDIO_FILE_RECEIVED
    // GOOD TO GO
    Serial.println("[AUDIO ARRAY] playback");
    setup_LEDC();
    play_audio_file();
    stop_sound();
  #else
    Serial.println("[AUDIO] fnf");
  #endif

  Serial.println("[SUCCESS] SETUP STAGE COMPLETE"); // esiapimasointdcoeihm :P
}

void loop() {
  delay(100);
}

//////////////////////////////////////////////////////////////////////////////////////////

//////////////////////// SETUP LEDC AND RMT //////////////////////////////////////////

void setup_LEDC() {
  REG_SET_BIT(SYSTEM_PERIP_CLK_EN0_REG, SYSTEM_LEDC_CLK_EN);
  REG_SET_BIT(SYSTEM_PERIP_RST_EN0_REG, SYSTEM_LEDC_RST);
  REG_CLR_BIT(SYSTEM_PERIP_RST_EN0_REG, SYSTEM_LEDC_RST);
  REG_WRITE(LEDC_CONF_REG, LEDC_CLK_EN_BIT | LEDC_APB_CLK_SEL_BIT);
  REG_WRITE(LEDC_TIMER0_CONF_REG, LEDC_TIMER0_PARA_UP);

  if (!ledcAttachChannel(AUDIO_PIN, AUDIO_PWM_CARRIER_HZ, PWM_RES_BITS, PWM_CHANNEL)) {
    Serial.println("[FAIL] LEDC setup failed!");
    while (true) {
      delay(1000);
    }
  }

  connect_gpio_output(GPIO_FUNC33_OUT_SEL_CFG_REG, GPIO_MATRIX_OUT_LEDC);
  REG_WRITE(LEDC_INT_CLR_REG, LEDC_TIMER0_OVF_INT_CLR);
  REG_SET_BIT(LEDC_CH0_CONF0_REG, LEDC_SIG_OUT_EN_CH0 | LEDC_PARA_UP_CH0);
  ledcWriteChannel(PWM_CHANNEL, 0);
  REG_SET_BIT(LEDC_CH0_CONF1_REG, LEDC_DUTY_START_CH0);
}

void setup_RMT() {
  uint32_t registerValue = 0U;

  REG_SET_BIT(SYSTEM_PERIP_CLK_EN0_REG, SYSTEM_RMT_CLK_EN);
  REG_SET_BIT(SYSTEM_PERIP_RST_EN0_REG, SYSTEM_RMT_RST);
  REG_CLR_BIT(SYSTEM_PERIP_RST_EN0_REG, SYSTEM_RMT_RST);

  registerValue = REG_READ(RMT_SYS_CONF_REG);
  registerValue &= ~RMT_APB_FIFO_MASK;
  registerValue |= RMT_CLK_EN;
  registerValue |= RMT_MEM_CLK_FORCE_ON;
  registerValue &= ~RMT_SCLK_DIV_NUM_MASK;
  REG_WRITE(RMT_SYS_CONF_REG, registerValue);

  registerValue = REG_READ(RMT_CH0_CONF0_REG);
  registerValue &= ~RMT_CARRIER_EN_CH0;
  registerValue &= ~RMT_DIV_CNT_CH0_MASK;
  registerValue |= (1u << RMT_DIV_CNT_CH0_SHIFT);
  registerValue |= RMT_IDLE_OUT_EN_CH0;
  registerValue &= ~RMT_IDLE_OUT_LV_CH0;
  REG_WRITE(RMT_CH0_CONF0_REG, registerValue);
  REG_SET_BIT(RMT_CH0_CONF0_REG, RMT_CONF_UPDATE_CH0);

  if (!rmtInit(LED_PIN, RMT_TX_MODE, RMT_MEM_NUM_BLOCKS_1, 10000000)) {
     //
     Serial.println("[FAIL] RMT init failed!");
     
     while (true) {
       delay(1000);
     }
  }

  connect_gpio_output(GPIO_FUNC14_OUT_SEL_CFG_REG, GPIO_MATRIX_OUT_RMT);
  rmtSetEOT(LED_PIN, 0);
  digitalWrite(LED_PIN, LOW);
}

///////////////////////////////////////////////////////////////////////////////////


void update_PWM(uint8_t pwmValue) {
  REG_WRITE(LEDC_CH0_DUTY_REG, ((uint32_t)pwmValue & 0xFFU) << 4);
  REG_SET_BIT(LEDC_CH0_CONF0_REG, LEDC_PARA_UP_CH0);
  REG_SET_BIT(LEDC_CH0_CONF1_REG, LEDC_DUTY_START_CH0);
  ledcWriteChannel(PWM_CHANNEL, pwmValue);
}


void play_sound_once(float toneFrequencyHz, uint32_t toneDurationMs) {
  
  uint32_t totalSampleCount = (toneDurationMs * AUDIO_SAMPLE_RATE) / 1000U;
  
  if (totalSampleCount == 0U) { totalSampleCount = 1U; }

   float phaseAccumulator = 0.0f;
  float phaseIncrement = toneFrequencyHz / (float)AUDIO_SAMPLE_RATE;

    for (uint32_t sampleIndex = 0; sampleIndex < totalSampleCount; ++sampleIndex) {
      uint8_t pwmSample = (phaseAccumulator < 0.5f) ? 255U : 0U;
      update_PWM(pwmSample);
      delayMicroseconds(g_audioSamplePeriodUs);

      phaseAccumulator += phaseIncrement;
      if (phaseAccumulator >= 1.0f) {
        phaseAccumulator -= 1.0f;
      }
    }
}

// This function is contingent on whether we have an audio array in the first place. HAS_AUDIO_ARRAY is dependent on the file array.h being present! Yay preprocessor directives. Very useful in embedded for space saving. And I definitely don't have a hard time with embedded development. Like at all! 
void play_audio_file() {
  #if AUDIO_FILE_RECEIVED
    uint32_t totalAudioSamples = sizeof(sampleArray) / sizeof(sampleArray[0]);
    uint32_t samplesPerLedRefresh = AUDIO_SAMPLE_RATE / LED_UPDATE_HZ;
    if (samplesPerLedRefresh == 0U) {
      samplesPerLedRefresh = 1U;
    }

        uint32_t currentWindowPeak = 0U;
        uint32_t heldPeak = 0U;
        uint32_t samplesAccumulatedInWindow = 0U; // 

    for (uint32_t sampleIndex = 0; sampleIndex < totalAudioSamples; ++sampleIndex) {
      uint8_t pwmSample = sampleArray[sampleIndex] & 0xFFU;
      uint32_t centeredMagnitude = (pwmSample > 127U) ? (pwmSample - 127U) : (127U - pwmSample);
      if (centeredMagnitude > currentWindowPeak) {
        currentWindowPeak = centeredMagnitude;
      }

      update_PWM(pwmSample);
      delayMicroseconds(g_audioSamplePeriodUs);

      ++samplesAccumulatedInWindow;
      if (samplesAccumulatedInWindow >= samplesPerLedRefresh) {
        if (currentWindowPeak > heldPeak) {
          heldPeak = currentWindowPeak;
        } else if (heldPeak > PEAK_DECAY_PER_FRAME) {
          heldPeak -= PEAK_DECAY_PER_FRAME;
        } else {
          heldPeak = 0U;
        }

        float normalizedAudioLevel = convert_sample_to_level((uint8_t)(127U + currentWindowPeak));
        uint32_t illuminatedLedCount = (uint32_t)(normalizedAudioLevel * (float)NUM_LEDS + 0.5f);
        if (illuminatedLedCount > NUM_LEDS) {
          illuminatedLedCount = NUM_LEDS;
        }

        uint32_t peakIndicatorLed = NUM_LEDS;
        if (heldPeak > 0U) {
          peakIndicatorLed = (uint32_t)(((float)heldPeak / 128.0f) * (float)NUM_LEDS);
          if (peakIndicatorLed >= NUM_LEDS) {
            peakIndicatorLed = NUM_LEDS - 1U;
          }
        }

        build_meter_led_pattern(illuminatedLedCount, compute_level_color(normalizedAudioLevel), peakIndicatorLed);
        transmit_led_signals();

        currentWindowPeak = 0U;
        samplesAccumulatedInWindow = 0U;
      }
    }

    clear_led_strip();
  #endif // disappears if no meet conditional
}

void stop_sound() {
  ledcWriteChannel(PWM_CHANNEL, 0); // write 0 to pwm
  ledcDetach(AUDIO_PIN);
  pinMode(AUDIO_PIN, OUTPUT);
  digitalWrite(AUDIO_PIN, LOW);
}

//////////////////////////////////// LED /////////////////////////////////////////

void build_single_led_pattern(uint32_t targetLedIndex, uint32_t rgbColor) {
  for (uint32_t ledIndex = 0; ledIndex < NUM_LEDS; ++ledIndex) {
    uint32_t ledColor = (ledIndex == targetLedIndex) ? rgbColor : 0U;
    encode_rgb_to_rmt(ledColor, &g_ledEncodedFrame[ledIndex * 24]);
  }
}

void build_meter_led_pattern(uint32_t activeLedCount, uint32_t meterColor, uint32_t peakLedIndex) {
  uint32_t peakMarkerColor = pack_rgb(
    apply_brightness_limit(255U),
    apply_brightness_limit(255U),
    apply_brightness_limit(255U)
  );

  uint32_t dimStepColor = pack_rgb(
    (uint8_t)(((meterColor >> 16) & 0xFFU) / 8U),
    (uint8_t)(((meterColor >> 8) & 0xFFU) / 8U),
    (uint8_t)((meterColor & 0xFFU) / 8U)
  );

  for (uint32_t ledIndex = 0; ledIndex < NUM_LEDS; ++ledIndex) {
    uint32_t ledColor = 0U;

    if (ledIndex < activeLedCount) {
      ledColor = meterColor;
    } else if (ledIndex == activeLedCount && activeLedCount < NUM_LEDS) {
      ledColor = dimStepColor;
    }

    if (peakLedIndex < NUM_LEDS && ledIndex == peakLedIndex) {
      ledColor = peakMarkerColor;
    }

    encode_rgb_to_rmt(ledColor, &g_ledEncodedFrame[ledIndex * 24]);
  }
}

// tramsmits
void transmit_led_signals() {
  while (!rmtWrite(LED_PIN, g_ledEncodedFrame, NUM_LEDS * 24, 100)) {
    delay(1);
  }
}

// clears the strip - example use is in reset of board.
void clear_led_strip() {
  build_single_led_pattern(NUM_LEDS, 0U);
  transmit_led_signals();
}

uint32_t pack_rgb(uint8_t redValue, uint8_t greenValue, uint8_t blueValue) {
  return ((uint32_t)redValue << 16) | ((uint32_t)greenValue << 8) | (uint32_t)blueValue;
}

uint32_t color_wheel(uint8_t wheelPosition) {
  wheelPosition = 255U - wheelPosition;

  if (wheelPosition < 85U) {
    return pack_rgb(255U - wheelPosition * 3U, 0U, wheelPosition * 3U);
  }

  if (wheelPosition < 170U) {
    wheelPosition -= 85U;
    return pack_rgb(0U, wheelPosition * 3U, 255U - wheelPosition * 3U);
  }

  wheelPosition -= 170U;
  return pack_rgb(wheelPosition * 3U, 255U - wheelPosition * 3U, 0U);
}

uint32_t compute_level_color(float normalizedAudioLevel) {
  if (normalizedAudioLevel < 0.0f) {
    normalizedAudioLevel = 0.0f;
  } else if (normalizedAudioLevel > 1.0f) {
    normalizedAudioLevel = 1.0f;
  }

  uint8_t redComponent = apply_brightness_limit((uint8_t)(255.0f * normalizedAudioLevel));
  uint8_t greenComponent = apply_brightness_limit((uint8_t)(255.0f * (1.0f - fabsf(normalizedAudioLevel - 0.5f) * 1.6f)));
  uint8_t blueComponent = apply_brightness_limit((uint8_t)(180.0f * (1.0f - normalizedAudioLevel)));

  return pack_rgb(redComponent, greenComponent, blueComponent);
}

uint8_t apply_brightness_limit(uint8_t rawChannelValue) {
  return (uint8_t)(((uint32_t)rawChannelValue * LED_BRIGHTNESS_SCALE) / 255U);
}

void encode_rgb_to_rmt(uint32_t rgbColor, rmt_data_t *encodedOutput) {
  uint8_t greenByte = (uint8_t)((rgbColor >> 8) & 0xFFU);
  uint8_t redByte = (uint8_t)((rgbColor >> 16) & 0xFFU);
  uint8_t blueByte = (uint8_t)(rgbColor & 0xFFU);
  uint8_t colorBytes[3] = {greenByte, redByte, blueByte};

  int encodedIndex = 0;
  for (int byteIndex = 0; byteIndex < 3; ++byteIndex) {
    for (int bitIndex = 7; bitIndex >= 0; --bitIndex) {
      bool isOneBit = ((colorBytes[byteIndex] >> bitIndex) & 0x01U) != 0;

      if (isOneBit) {
        encodedOutput[encodedIndex].level0 = 1;
        encodedOutput[encodedIndex].duration0 = 8;
        encodedOutput[encodedIndex].level1 = 0;
        encodedOutput[encodedIndex].duration1 = 4;
      } else {
        encodedOutput[encodedIndex].level0 = 1;
        encodedOutput[encodedIndex].duration0 = 4;
        encodedOutput[encodedIndex].level1 = 0;
        encodedOutput[encodedIndex].duration1 = 8;
      }

      ++encodedIndex;
    }
  }
}

/////////////////////////// START UP TEST /////////////////////////////////////////
// tests the audio - can tell that the program will work usually just from this.
void run_startup_test() {
  clear_led_strip();

  play_sound_once(SPEAKER_TEST_HZ, SPEAKER_TEST_MS); // beeeeeep
  stop_sound();

  clear_led_strip();
}
//////////////////////////////////////////////////////////////////////////////////

float convert_sample_to_level(uint8_t audioSample) {
  float centeredLevel = fabsf(((float)audioSample - 127.5f) / 127.5f);
  if (centeredLevel < MIN_AUDIO_LEVEL) {
    return 0.0f;
  }

  float normalizedLevel = (centeredLevel - MIN_AUDIO_LEVEL) / (1.0f - MIN_AUDIO_LEVEL);
  return sqrtf(normalizedLevel);
}
