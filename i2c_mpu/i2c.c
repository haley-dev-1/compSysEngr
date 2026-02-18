/* In this lab we will use the Arduino IDE’s I/O abstraction, i.e. the pinMode() and digitalWrite()
functions, as opposed to low-level programming of the esp32 GPIO matrix and IO MUX. Also, assign
constants to assign the pins we use for the I2C channel to the MPU-6050, pins 21 and 22. */
#include<stdio.h>
#include<Arduino.h>
#include<math.h>

// pins required
#define SCL 1
#define SDA 2



// relevant registers
#define MPUADDR 0x68

// power management register for MPU 6050
#define PWR_MGMT_REG 0x68 // todo: for this lab, we must set the resister go 0 on startup.

// table 4: MPU6050 Accelerometer data registers
#define X_ACCEL_15_8 0x3B
#define X_ACCEL_7_0 0x3C
#define Y_ACCEL_15_8 0x3D
#define Y_ACCEL_7_0 0x3E
#define Z_ACCEL_15_8 0x3F
#define Z_ACCEL_7_0 0x3E

/* Next, set the pin mode of SCL to OUTPUT_OPEN_DRAIN: */

/* You can pulse the clock on this pin using the following code:
1 digitalWrite(SCL, HIGH);
2 delayMicroseconds(10);
3 digitalWrite(SCL, LOW); 
*/

  // start sequence for i2c transaction, per lab instructions: pull SDA low while SCL is high
void i2c_start(void){ 

    // pull scl high
    digitalWrite(SCL, HIGH); 
    delayMicroseconds(10);
    
    // pull sda low while scl is high
    digitalWrite(SDA, LOW); 
    delayMicroseconds(10);

    printf("i2c start worked");
  
  }

int i2cStop() {
    
    // pull scl high
    digitalWrite(SCL, HIGH);
    delayMicroseconds(10);

    // pull sda high
    digitalWrite(SDA, HIGH);
    delayMicroseconds(10);
    
    printf("i2c stop - worked");
    return 0; // no error

 }

 int i2cWrite() {

    pinMode(SDA, OUTPUT_OPEN_DRAIN);
    digitalWrite(SDA, LOW);

 }

void setup_power_mgmt() {

    // --- per lab instructions: write the power management (PWR_MGMT_REG) register to 0 ----
    i2cStart(); // starts tarnsaction
    i2cWriteByte(MPU_ADDR << 1);   // write mode (r/w = 0 means a "write" in i2c) & MPU_ADDR << 1 puts us in write mode
    i2cWriteByte(PWR_MGMT_REG); // 9-16: master sends register address (0x6B: PWR_MGMT_REG)
    i2cWriteByte(0x00); // 18-25 master sends 0 to slave, per lab instructions (set the power management register to 0)
    i2cStop();  // stop transaction

    printf("power management setup worked");

    return;
}

void setup() {

    printf("Lab 2 - I2C protocol!");
    Serial.begin(115200);

    pinMode(SCL, OUTPUT_OPEN_DRAIN); // per directions... set using Arduino I/O instead of GPIO abtraction
    
    // we need sda and scl high per i2c spec. We set them here initially.
    pinMode(SDA, OUTPUT_OPEN_DRAIN); // "need to change the
mode of SDA to INPUT_PULLUP when receiving on this pin and to OUTPUT_OPEN_DRAIN when transmitting on this pin"
    digitalWrite(SCL, HIGH);
    digitalWrite(SDA, HIGH);

} 

void loop() {
    
    // ------ Read and convert accel_x, accel_y, and accel_z to XY, XZ, and YZ tilt -------

    float XY = i2cRead();

    // continuous angle computations will occur heCAre...
    XY = atan2f(accel_x, accel_y) * RAD_TO_DEG;
    XZ = atan2f(accel_x, accel_z) * RAD_TO_DEG;
    ZY = atan2f(accel_z, accel_y) * RAD_TO_DEG; 

    // print those values to console ...
    printf(XY, XZ, ZY%d, XY, XZ, YZ)
    
    sleep(1000); // "repeat every 1 second" per Measuring angle part of rubric
}

/* 
I2C write to MPU-6050 (40 points):
• (5) start bit: pull SDA low while SCL is high
• (5) change SDA while SCL is low
• (4) pulse SCL with each address bit in 7 cycles (0x68)
• (4) pulse SCL with R/W bit set to 0
• (4) read acknowledgement aer address and print message on NACK
• (4) send register address in 8 cycles (0x6B)
• (4) read acknowledgement aer address and print message on NACK
• (5) send data to write in 8 cycles
• (5) stop bit: pull SDA high while SCL is high
I2C read from MPU-6050 (35 points):
 transaction 1:
• (0) start bit: pull SDA low while SCL is high
• (0) change SDA while SCL is low
• (0) pulse SCL with each address bit in 7 cycles (0x68)
• (0) pulse SCL with R/W bit set to 0
• (0) read acknowledgement aer address and print message on NACK
• (0) send register address in 8 cycles (0x6B)
• (0) read acknowledgement aer address and print message on NACK
• (5) stop bit: pull SDA high while SCL is high
 transaction 2:
• (5) start bit: pull SDA low while SCL is high
• (5) change SDA while SCL is low
• (5) pulse SCL with each address bit (0x68)
• (5) set R/W to 1
• (5) read acknowledgement aer address and print message on NACK
• (5) pulse SCL while reading data bits
 Measuring angle (25 points)
• (10) Read and convert accel_x, accel_y, and accel_z to XY, XZ, and YZ tilt
• (5) Repeat every 1 second
• (10) Demo*/

