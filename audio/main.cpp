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
#define SYSTEM_PERIP_CLK_EN0_REG 0x600C0018 // turns on RMT (lab steup says 0x0018... I'm confused) #TODO
#define SYSTEM_PERIP_RST_EN0_REG 0x600C0020 // disable reset
// are used to configure RMT-specific settings 
#define RMT_SYS_CONF_REG  0x600160C0 // enable RMT 
#define RMT_CH0_CONF0_REG 0x60016020 // set clock divider, disable carrier
#define RMT_INT_RAW_REG 0x60016070 // check if RMT is finished transmitting
#define RMT_INT_CLR_REG 0x6001607C // clear the interrupt indicating completion
#define RMT_RAM 0x60016800 // array of 25 values to define output pattern

// for LEDC PWM Control, in function send_LEDC_PWM. Check LEDC's int_raw_reg to see if we must update PWM value..



/*
To write to registers, use REG_WRITE(REG_ADDRESS, DATA);
To read from registers, use REG_READ(REG_ADDRESS);
To set a single bit in a register, do REG_SET_BIT(REG_ADDRESS, BITMASK);
To clear a single bit, do REG_CLR_BIT(REG_ADDRESS, BITMASK);
*/

/* initialize ESP32 remote control (RMT) transceiver*/
void setup_RMT() {

    Serial.println("[SET-UP] Beginning set-up for RMT...");
    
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

    Serial.println("[SET-UP COMPLETE] Set-up for RMT complete...");

}


void setup_LEDC() {
    Serial.println("[SET-UP] Beginning set-up for LEDC...");

    // turn on LEDC: set bit 11 in SYSTEM_PERIP_CLK_EN0_REG
    REG_SET_BIT(SYSTEM_PERIP_CLK_EN0_REG, (1 << 11));
    
    // take LEDC out of reset: clear bit 11 in SYSTEM_PERIP_RST_EN0_REG (or set and clear to ensure reset)
    REG_SET_BIT(SYSTEM_PERIP_RST_EN0_REG, (1 << 11));
    REG_CLR_BIT(SYSTEM_PERIP_RST_EN0_REG, (1 << 11));

    /* in LEDC_CONF_REG:
        set bit 31 to 1 to enable the clock to the LEDC's registers
        set bit 0 to 1 to select the APB clock
    */
    REG_SET_BIT(LEDC_CONF_REG, (1 << 31));
    REG_SET_BIT(LEDC_CONF_REG, (1 << 0));
    
    /* in LEDC_TIMER0_CONF_REG:
    First, compute the clock divider value. Our reference clock is 80 MHz, and we need to divide the clock to
    make it match our audio sample rate, which we will denote as R. The divider is set as a whole part and
    a fractional part. The whole part is computed as floor(80e6 / R). The fractional part can be computed
    as the nearest multiple of 1/256, so you can compute it as (80e6/R - floor(80e6/R))*256. Once you have
    this:
        (1) Set LEDC_DUTY_RES to 8 (as given by the sample size in your audio file).
        (2) Set LEDC_TIMER0_RST to 0 (bit 23).
        (3) Set LEDC_CLK_DIV_TIMERx to (10.8 bit divider value calculated above)
        (4) Set LEDC_TIMER0_PARA_UP (bit 25) to commit changes.
    */

    // clock divier value calculation
    uint32_t R = 44100; // sample rate
    uint32_t refer_clock_value = 80000000;
    uint32_t whole_part = refer_clock_value/R; //whole part of divider
    uint32_t fractional_part = (refer_clock_value % R) * (256/R); //fractional part of divider
    uint32_t divider_value = (whole_part << 8) | (fractional_part); // combine whole and fractional parts into a single value

    // the rest of the calculation (steps1-4)
    REG_SET_BIT(LEDC_TIMER0_CONF_REG, (8<<5));// set LEDC_DUTY_RES to 8
    REG_CLR_BIT(LEDC_TIMER0_CONF_REG, (1<<23));// set LEDC_TIMER0_RST to 0
    // Set LEDC_CLK_DIV_TIMERx to the divider value calculated above
    REG_SET_BIT(LEDC_TIMER0_CONF_REG, (1<<25));// set LEDC_TIMER0_PARA_UP to commit changes
       
    // In the LEDC_CH0_CONF0_REG: 
    REG_SET_BIT(LEDC_CH0_CONF0_REG, (1<<2)); // set bit 2 to enable LEDC
    REG_CLR_BIT(LEDC_CH0_CONF0_REG, (0x3<<9)); // set LEDC_TIMER_SEL_CH0 to 0
    REG_SET_BIT(LEDC_CH0_CONF0_REG, (1<<4)); // set LEDC_PARA_UP_CH0 (bit 4) to 1
    
    // there are more instructions about sending information ...
    
    Serial.println("[SET-UP COMPLETE] Set-up for LEDC complete...");
}

static void send_LEDC_PWM(uint32_t sample) {
    // In LEDC_INT_RAW_REG (0x00C0) and LEDC_INT_CLR_REG (0x00CC):
        // The LEDC_TIMER0_OVF_INT_RAW bit in the LEDC_INT_RAW_REG indicates 
        // that the counter associated with the LEDC channel overflowed and 
        // that one period of the PWM signal just completed. When this bit 
        // is set, clear it by writing the LEDC_TIMER0_OVF_INT_CLR.
    // In the LEDC_CHn_DUTY_REG (0x0008 + 0x14*n), n: 0-7.:
                // LEDC_CH0_DUTY_REG 0x0008
        // Write the duty cycle into the whole bits of the LEDC_CHn_DUTY_REG. 
        // Be sure to shi the whole bits by 4 bits to the le to set its 
        // fraction bits to 0. In the LEDC_CH0_CONF0_REG (shown above), set 
        // the LEDC_PARA_UP_CH0 bit.
    // In LEDC_CH0_CONF1_REG (0x000C + 0x14*n), n: 0-7: 0x000C + 0x14*n = 0x000C  
        // In the LEDC_CH0_CONF1_REG, set the LEDC_DUTY_START_CH0 bit.

     // wait until one PWM period completes
    while ((REG32(LEDC_INT_RAW_REG) & LEDC_TIMER0_OVF_INT_RAW_BIT) == 0u) {
    }

    // clear that interrupt flag
    REG32(LEDC_INT_CLR_REG) = LEDC_TIMER0_OVF_INT_CLR_BIT;

    // write duty value, shifted left 4 bits
    REG32(LEDC_CH0_DUTY_REG) = (sample << 4);

    // commit parameter update
    REG32(LEDC_CH0_CONF0_REG) |= LEDC_PARA_UP_CH0_BIT;

    // start duty update
    REG32(LEDC_CH0_CONF1_REG) |= LEDC_DUTY_START_CH0_BIT;


}

/* UPDATES THE PWM OUTPUT... 
    PARAMETERS:
        - initial is a flag that specifies if this is the first time the PWM is being output
        - sample is the sample (duty cycle value) to output. 
    The function should check the LEDC_INT_RAW_REG to determine if it is time to update the PWM value. 
    If not, the function should return without writing to any peripherals unless the initial flag is set. 
    */
void update_PWM (uint32_t initial,uint32_t sample) {

}

/* Write a function named  that will update
all five LEDs to colors as given by the array color*/
void transmit_led_signal(uint32_t *colors) {
    
}

void setup() {
    Serial.begin(115200);
    setup_RMT();
    setup_LEDC();

}

void loop() {
    Serial.println("looping");
    serial.delay(1000);

}