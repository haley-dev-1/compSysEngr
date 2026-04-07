#include <stdint.h> // uint32_t

// in this lab, All register addresses must be named using #define, e.g.
#define LEDC_TIMER0_CONF_REG 0x600190A0 // set reference clock, divider, and duty cycle width register address purpose
#define LEDC_CONF_REG 0x600190D0 //Enables and selects LEDC clock
#define LEDC_CH0_CONF0_REG 0x60019000 //idle value, enable, select timer
#define LEDC_CH0_CONF1_REG 0x6001900C //commits configuration changes
#define LEDC_CH0_DUTY_REG 0x60019008 // duty cycle
#define LEDC_INT_RAW_REG 0x600190C0 //interrupt status
#define LEDC_INT_CLR_REG 0x600190CC //clear interrupt

// global registers for setup_RMT that allow the RMT peripheral to be enabled and taken out of reset.
#define SYSTEM_PERIP_CLK_ENO_REG 0x0018
#define SYSTEM_PERIP_RST_ENO_REG 0x0020
// are used to configure RMT-specific settings 
#define RMT_SYS_CONF_REG  0x00C0
#define RMT_CH0_CONF0_REG ????

/*
To write to registers, use REG_WRITE(REG_ADDRESS, DATA);
To read from registers, use REG_READ(REG_ADDRESS);
To set a single bit in a register, do REG_SET_BIT(REG_ADDRESS, BITMASK);
To clear a single bit, do REG_CLR_BIT(REG_ADDRESS, BITMASK);
*/

/* initialize ESP32 remote control (RMT) transceiver*/
void setup_RMT() {

    // SYSTEM_RMT_CLK_EN = SYSTEM_PERIP_CLK_ENO_REG << 1; // turn on bit 9 to turn on RMT

    // SYSTEM_PERIP_RST_EN0_REG Pull RMT out of reset; set SYSTEM_RMT_RST (bit 9) to 0 (may want to set to 1, then to 0 to ensure reset).

    // RMT_SYS_CONF_REG
        // Set RMT_APB_FIFO_MASK to 0.
        // Set RMT_CLK_EN (bit 31) to 1.
        // Set RMT_MEM_CLK_FORCE_ON (bit 1) to 1.
        //Set RMT_SCLK_DIV_NUM to 0 (sets clock divider to 1; NUM+1).

    //  RMT_CHn_CONF0_REG_S3
        // Set RMT_CARRIER_EN_CH0 to 0 to disable RMT carrier frequency.
        // Set RMT_DIV_CNT_CH0 to 1.
        // Set RMT_IDLE_OUT_EN_CH0 to 1 to drive the output to logic-0 when the RMT is not transmitting (this
        // enables the WS2812 reset functionality).
        // Set the RMT_IDLE_OUT_LV_CH0 to 0 to set the output to 0 when the RMT is idle.
        // Set RMT_CONF_UPDATE_CH0 (bit 24) to 1.

}
void setup_LEDC() {

}
/* that updates the PWM output. The parameter initial is a flag that specifies if this is the first time
the PWM is being output, and sample is the sample (duty cycle value) to output. The function
should check the LEDC_INT_RAW_REG to determine if it is time to update the PWM value. If not,
the function should return without writing to any peripherals unless the initial flag is set. */
void update_PWM (uint32_t initial,uint32_t sample) {

}

/* Write a function named  that will update
all five LEDs to colors as given by the array color*/
void transmit_led_signal(uint32_t *colors) {
    
}

void setup() {

}

void loop() {

}