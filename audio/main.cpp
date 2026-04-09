#include <Arduino.h>
#include <math.h>

#if __has_include("array.h")
#include "array.h"
#define HAS_AUDIO_ARRAY 1
#else
#define HAS_AUDIO_ARRAY 0
#endif

#define AUDIO_PIN 33
#define LED_PIN 14

#define PWM_CHANNEL 0
#define PWM_RES_BITS 8
#define AUDIO_PWM_CARRIER_HZ 80000U

#define NUM_LEDS 100
#define COLOR_STEPS 96
#define COLOR_STEP_DELAY_MS 20
#define SPEAKER_TEST_HZ 700.0f
#define SPEAKER_TEST_MS 150U
#define LED_UPDATE_HZ 100U
#define MIN_AUDIO_LEVEL 0.02f
#define PEAK_DECAY_PER_FRAME 2
#define LED_BRIGHTNESS_SCALE 48U

#if HAS_AUDIO_ARRAY
#define AUDIO_SAMPLE_RATE sampleRate
#else
#define AUDIO_SAMPLE_RATE 16000 // alex said 16000 is ideal
#endif

static uint32_t sample_period_us;
static rmt_data_t led_frame[NUM_LEDS * 24];

void setup_LEDC();
void setup_RMT();
void play_square_wave_once(float frequency_hz, uint32_t duration_ms);
void play_audio_array_once();
void stop_audio_output();

void build_single_led_frame(uint32_t active_index, uint32_t color);
void build_meter_frame(uint32_t lit_count, uint32_t color, uint32_t peak_index);
void send_led_frame();
void clear_leds();
uint32_t make_color(uint8_t r, uint8_t g, uint8_t b);
uint32_t wheel_color(uint8_t pos);
uint32_t level_color(float normalized_level);
uint8_t scale_brightness(uint8_t channel_value);
void encode_color_to_rmt(uint32_t color, rmt_data_t *out);
void run_setup_stage();
float sample_to_level(uint8_t sample);

void setup() {
  Serial.begin(115200);
  delay(500);

  sample_period_us = 1000000UL / AUDIO_SAMPLE_RATE;

  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, LOW);

  setup_LEDC();
  setup_RMT();

  Serial.println("SETUP STAGE: speaker + LED hardware test starting");
  run_setup_stage();

  #if HAS_AUDIO_ARRAY
  Serial.println("AUDIO ARRAY: playback");
  setup_LEDC();
  play_audio_array_once();
  stop_audio_output();
  #else
  Serial.println("AUDIO: file not found");
  Serial.println("AUDIO: skipping playback");
  #endif

  Serial.println("SETUP STAGE COMPLETE");
}

void loop() {
  delay(1000);
}

void setup_LEDC() {
  if (!ledcAttachChannel(AUDIO_PIN, AUDIO_PWM_CARRIER_HZ, PWM_RES_BITS, PWM_CHANNEL)) {
    Serial.println("LEDC attach failed!");
    while (true) {
      delay(1000);
    }
  }

  ledcWriteChannel(PWM_CHANNEL, 0);
}

void setup_RMT() {
  if (!rmtInit(LED_PIN, RMT_TX_MODE, RMT_MEM_NUM_BLOCKS_1, 10000000)) {
    Serial.println("RMT init failed!");
    while (true) {
      delay(1000);
    }
  }

  rmtSetEOT(LED_PIN, 0);
  digitalWrite(LED_PIN, LOW);
}

void play_square_wave_once(float frequency_hz, uint32_t duration_ms) {
  uint32_t total_samples = (duration_ms * AUDIO_SAMPLE_RATE) / 1000U;
  if (total_samples == 0U) {
    total_samples = 1U;
  }

  float phase = 0.0f;
  float phase_step = frequency_hz / (float)AUDIO_SAMPLE_RATE;

  for (uint32_t i = 0; i < total_samples; ++i) {
    uint8_t sample = (phase < 0.5f) ? 255U : 0U;
    ledcWriteChannel(PWM_CHANNEL, sample);
    delayMicroseconds(sample_period_us);

    phase += phase_step;
    if (phase >= 1.0f) {
      phase -= 1.0f;
    }
  }
}

void play_audio_array_once() {
  #if HAS_AUDIO_ARRAY
  uint32_t sample_count = sizeof(sampleArray) / sizeof(sampleArray[0]);
  uint32_t samples_per_led_frame = AUDIO_SAMPLE_RATE / LED_UPDATE_HZ;
  if (samples_per_led_frame == 0U) {
    samples_per_led_frame = 1U;
  }

  uint32_t window_peak = 0U;
  uint32_t latched_peak = 0U;
  uint32_t samples_in_window = 0U;

  for (uint32_t i = 0; i < sample_count; ++i) {
    uint8_t sample = sampleArray[i] & 0xFFU;
    uint32_t centered = (sample > 127U) ? (sample - 127U) : (127U - sample);
    if (centered > window_peak) {
      window_peak = centered;
    }

    ledcWriteChannel(PWM_CHANNEL, sample);
    delayMicroseconds(sample_period_us);

    ++samples_in_window;
    if (samples_in_window >= samples_per_led_frame) {
      if (window_peak > latched_peak) {
        latched_peak = window_peak;
      } else if (latched_peak > PEAK_DECAY_PER_FRAME) {
        latched_peak -= PEAK_DECAY_PER_FRAME;
      } else {
        latched_peak = 0U;
      }

      float normalized_level = sample_to_level((uint8_t)(127U + window_peak));
      uint32_t lit_count = (uint32_t)(normalized_level * (float)NUM_LEDS + 0.5f);
      if (lit_count > NUM_LEDS) {
        lit_count = NUM_LEDS;
      }

      uint32_t peak_led = NUM_LEDS;
      if (latched_peak > 0U) {
        peak_led = (uint32_t)(((float)latched_peak / 128.0f) * (float)NUM_LEDS);
        if (peak_led >= NUM_LEDS) {
          peak_led = NUM_LEDS - 1U;
        }
      }

      build_meter_frame(lit_count, level_color(normalized_level), peak_led);
      send_led_frame();

      window_peak = 0U;
      samples_in_window = 0U;
    }
  }

  clear_leds();
  #endif
}

void stop_audio_output() {
  ledcWriteChannel(PWM_CHANNEL, 0);
  ledcDetach(AUDIO_PIN);
  pinMode(AUDIO_PIN, OUTPUT);
  digitalWrite(AUDIO_PIN, LOW);
}

void build_single_led_frame(uint32_t active_index, uint32_t color) {
  for (uint32_t i = 0; i < NUM_LEDS; ++i) {
    uint32_t pixel_color = (i == active_index) ? color : 0U;
    encode_color_to_rmt(pixel_color, &led_frame[i * 24]);
  }
}

void build_meter_frame(uint32_t lit_count, uint32_t color, uint32_t peak_index) {
  uint32_t peak_color = make_color(
    scale_brightness(255U),
    scale_brightness(255U),
    scale_brightness(255U)
  );
  uint32_t dim_color = make_color(
    (uint8_t)(((color >> 16) & 0xFFU) / 8U),
    (uint8_t)(((color >> 8) & 0xFFU) / 8U),
    (uint8_t)((color & 0xFFU) / 8U)
  );

  for (uint32_t i = 0; i < NUM_LEDS; ++i) {
    uint32_t pixel_color = 0U;

    if (i < lit_count) {
      pixel_color = color;
    } else if (i == lit_count && lit_count < NUM_LEDS) {
      pixel_color = dim_color;
    }

    if (peak_index < NUM_LEDS && i == peak_index) {
      pixel_color = peak_color;
    }

    encode_color_to_rmt(pixel_color, &led_frame[i * 24]);
  }
}

void send_led_frame() {
  while (!rmtWrite(LED_PIN, led_frame, NUM_LEDS * 24, 100)) {
    delay(1);
  }
}

void clear_leds() {
  build_single_led_frame(NUM_LEDS, 0U);
  send_led_frame();
}

uint32_t make_color(uint8_t r, uint8_t g, uint8_t b) {
  return ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)b;
}

uint32_t wheel_color(uint8_t pos) {
  pos = 255U - pos;
  if (pos < 85U) {
    return make_color(255U - pos * 3U, 0U, pos * 3U);
  }
  if (pos < 170U) {
    pos -= 85U;
    return make_color(0U, pos * 3U, 255U - pos * 3U);
  }

  pos -= 170U;
  return make_color(pos * 3U, 255U - pos * 3U, 0U);
}

uint32_t level_color(float normalized_level) {
  if (normalized_level < 0.0f) {
    normalized_level = 0.0f;
  } else if (normalized_level > 1.0f) {
    normalized_level = 1.0f;
  }

  uint8_t red = scale_brightness((uint8_t)(255.0f * normalized_level));
  uint8_t green = scale_brightness((uint8_t)(255.0f * (1.0f - fabsf(normalized_level - 0.5f) * 1.6f)));
  uint8_t blue = scale_brightness((uint8_t)(180.0f * (1.0f - normalized_level)));

  return make_color(red, green, blue);
}

uint8_t scale_brightness(uint8_t channel_value) {
  return (uint8_t)(((uint32_t)channel_value * LED_BRIGHTNESS_SCALE) / 255U);
}

void encode_color_to_rmt(uint32_t color, rmt_data_t *out) {
  uint8_t g = (uint8_t)((color >> 8) & 0xFFU);
  uint8_t r = (uint8_t)((color >> 16) & 0xFFU);
  uint8_t b = (uint8_t)(color & 0xFFU);
  uint8_t bytes[3] = {g, r, b};

  int idx = 0;
  for (int byte_i = 0; byte_i < 3; ++byte_i) {
    for (int bit = 7; bit >= 0; --bit) {
      bool one = ((bytes[byte_i] >> bit) & 0x01U) != 0;

      if (one) {
        out[idx].level0 = 1;
        out[idx].duration0 = 8;
        out[idx].level1 = 0;
        out[idx].duration1 = 4;
      } else {
        out[idx].level0 = 1;
        out[idx].duration0 = 4;
        out[idx].level1 = 0;
        out[idx].duration1 = 8;
      }
      ++idx;
    }
  }
}

void run_setup_stage() {
  clear_leds();

  play_square_wave_once(SPEAKER_TEST_HZ, SPEAKER_TEST_MS);
  stop_audio_output();

  clear_leds();
}

float sample_to_level(uint8_t sample) {
  float centered = fabsf(((float)sample - 127.5f) / 127.5f);
  if (centered < MIN_AUDIO_LEVEL) {
    return 0.0f;
  }

  float normalized = (centered - MIN_AUDIO_LEVEL) / (1.0f - MIN_AUDIO_LEVEL);
  return sqrtf(normalized);
}
