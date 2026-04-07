#include <stdint.h> // uint32_t
#include <arduino.h> // regsetbit

// in this lab, All register addresses must be named using #define, e.g.
#define LEDC_TIMER0_CONF_REG 0x600190A0 // set reference clock, divider, and duty cycle width register address purpose
#define LEDC_CONF_REG 0x600190D0 //Enables and selects LEDC clock
#define LEDC_CH0_CONF0_REG 0x60019000 //idle value, enable, select timer
#define LEDC_CH0_CONF1_REG 0x6001900C //commits configuration changes
#define LEDC_CH0_DUTY_REG 0x60019008 // duty cycle
#define LEDC_INT_RAW_REG 0x600190C0 //interrupt status
#define LEDC_INT_CLR_REG 0x600190CC //clear interrupt

// global registers for setup_RMT that allow the RMT peripheral to be enabled and taken out of reset.
#define SYSTEM_PERIP_CLK_ENO_REG 0x600C0018 // turns on RMT
#define SYSTEM_PERIP_RST_ENO_REG 0x600C0020 // disable reset
// are used to configure RMT-specific settings 
#define RMT_SYS_CONF_REG  0x600160C0 // enable RMT 
#define RMT_CH0_CONF0_REG 0x60016020 // set clock divider, disable carrier
#define RMT_INT_RAW_REG 0x60016070 // check if RMT is finished transmitting
#define RMT_INT_CLR_REG 0x6001607C // clear the interrupt indicating completion
#define RMT_RAM 0x60016800 // array of 25 values to define output pattern

/*
To write to registers, use REG_WRITE(REG_ADDRESS, DATA);
To read from registers, use REG_READ(REG_ADDRESS);
To set a single bit in a register, do REG_SET_BIT(REG_ADDRESS, BITMASK);
To clear a single bit, do REG_CLR_BIT(REG_ADDRESS, BITMASK);
*/

/* initialize ESP32 remote control (RMT) transceiver*/
void setup_RMT() {
    
    REG_SET_BIT(SYSTEM_PERIP_CLK_ENO_REG, (1 << 9)); // enable RMT clock (bit 9)

    // pulls RMT out of reset 
    REG_SET_BIT(SYSTEM_PERIP_RST_ENO_REG, (1 << 9)); // set bit 9 to 1
    REG_CLR_BIT(SYSTEM_PERIP_RST_ENO_REG, (1 << 9)); // then to 0

    // configure RMT_SYS_CONF_REG
    REG_CLR_BIT(RMT_SYS_CONF_REG, (1 << 30)); // set RMT_APB_FIFO_MASK to 0 (bit 30)
    REG_SET_BIT(RMT_SYS_CONF_REG, (1 << 31)); //set RMT_CLK_EN (bit 31) to 1
    REG_SET_BIT(RMT_SYS_CONF_REG, (1 << 1));  // set RMT_MEM_CLK_FORCE_ON (bit 1) to 1
    // set RMT_SCLK_DIV_NUM to 0 to clear bits for thee clock divider
    // adjust bit positions based on RMT_SCLK_DIV_NUM field

    // configre RMT_CH0_CONF0_REG
    REG_CLR_BIT(RMT_CH0_CONF0_REG, (1 << 9)); //seet RMT_CARRIER_EN_CH0 to 0 (disable carrier)
    
    // set RMT_DIV_CNT_CH0 to 1 (adjust bit position as needed)
    REG_SET_BIT(RMT_CH0_CONF0_REG, (1 << 4)); //set RMT_IDLE_OUT_EN_CH0 to 1
    REG_CLR_BIT(RMT_CH0_CONF0_REG, (1 << 5)); //set RMT_IDLE_OUT_LV_CH0 to 0
    REG_SET_BIT(RMT_CH0_CONF0_REG, (1 << 24)); //set RMT_CONF_UPDATE_CH0 (bit 24) to 1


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