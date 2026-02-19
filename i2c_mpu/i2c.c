/*
 * Work done by haley lind and michael stewart
 * csce491 project 2 - i2c protocol with IMU (gyro + accel) w/ arduino (not gpio - pinmode and digitalwrite)
 */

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
#define MPU_ADDR 0x68

// power management register for MPU 6050
#define PWR_MGMT_REG 0x6B

// table 4: MPU6050 Accelerometer data registers
#define X_ACCEL_15_8 0x3B // accel_xout_h
#define X_ACCEL_7_0 0x3C // accel_xout_l
#define Y_ACCEL_15_8 0x3D // accel_yout_h
#define Y_ACCEL_7_0 0x3E // accel_yout_l
#define Z_ACCEL_15_8 0x3F //accel_zout_h 
#define Z_ACCEL_7_0 0x40 //accel_zout_l

// needed for conversion to g units
#define ACCEL_SCALE_2G 16384.0

// start sequence for i2c transaction, per lab instructions: pull SDA low while SCL is high
void i2c_start(void){ 

    // pinMode(SDA, OUTPUT_OPEN_DRAIN); 
    // pinMode(SCL, OUTPUT_OPEN_DRAIN); 
    pinMode(SDA, OUTPUT);
    pinMode(SCL, OUTPUT);

    // pull scl high
    digitalWrite(SCL, HIGH); 
    delayMicroseconds(10);
    
    // pull sda low while scl is high
    digitalWrite(SDA, LOW); 
    delayMicroseconds(10);

    // then pull scl low to begin transmission
    digitalWrite(SCL, LOW); 
    delayMicroseconds(10);

    // Serial.println("i2c start worked"); 
  
  }

void i2cStop() {
    
  pinMode(SDA, OUTPUT);       // or OUTPUT_OPEN_DRAIN if you prefer
  digitalWrite(SDA, LOW);     // ensure low first
  delayMicroseconds(10);

  digitalWrite(SCL, HIGH);
  delayMicroseconds(10);

  digitalWrite(SDA, HIGH);    // STOP: SDA rises while SCL high
  delayMicroseconds(10);

  // Serial.println("i2c stop - worked");

 }

/// writing a byte with i2c
bool i2cWriteByte(unsigned char data) {

    pinMode(SDA, OUTPUT_OPEN_DRAIN);

    for(int i=0;i<8;i++){

        // send MSB first
        if(data & 0x80)
            digitalWrite(SDA, HIGH);
        else
            digitalWrite(SDA, LOW);

        delayMicroseconds(5);

        // pulse clock
        digitalWrite(SCL, HIGH);
        delayMicroseconds(5);

        digitalWrite(SCL, LOW);
        delayMicroseconds(5);

        data <<=1;
    }

    // read ACK
    pinMode(SDA, INPUT_PULLUP);

    digitalWrite(SCL, HIGH);
    delayMicroseconds(5);

    bool ack = !digitalRead(SDA);

    digitalWrite(SCL, LOW);

    pinMode(SDA, OUTPUT_OPEN_DRAIN);

    if(!ack)
        Serial.println("NACK received");

    return ack;
}

// i2c read byte
unsigned char i2cReadByte(bool ack){

    unsigned char data=0;
    pinMode(SDA, INPUT_PULLUP);

    for(int i=0;i<8;i++){

        digitalWrite(SCL, HIGH);
        delayMicroseconds(5);

        data <<=1;

        if(digitalRead(SDA))
            data |=1;

        digitalWrite(SCL, LOW);
        delayMicroseconds(5);
    }

    // send ACK or NACK

    pinMode(SDA, OUTPUT_OPEN_DRAIN);

    if(ack) {
        digitalWrite(SDA, LOW);
    }
    else {
        digitalWrite(SDA, HIGH);
    }

    digitalWrite(SCL, HIGH);
    delayMicroseconds(5);

    digitalWrite(SCL, LOW);
    delayMicroseconds(5);

    digitalWrite(SDA, HIGH);

    return data;
}



void setup_power_mgmt() {

    // --- per lab instructions: write the power management (PWR_MGMT_REG) register to 0 ----
    i2c_start(); // starts tarnsaction

    i2cWriteByte(MPU_ADDR << 1);   // write mode

    i2cWriteByte(PWR_MGMT_REG); 

    i2cWriteByte(0x00); 

    i2cStop();  // stop transaction

    Serial.println("power management setup worked");

    return;
}

// Read exactly one MPU register (simple, not optimized)
uint8_t mpuReadRegister(uint8_t reg){
    uint8_t value;

    // transaction 1: write register address

    i2c_start();
    i2cWriteByte((MPU_ADDR << 1) | 0);
    i2cWriteByte(reg);
    i2cStop();  


    // transaction 2: read register
    i2c_start();
    i2cWriteByte((MPU_ADDR << 1) | 1);
    value = i2cReadByte(false);
    i2cStop();

    return value;
}



void setup() {

    delay(1000);

    Serial.begin(115200);
    delay(1000);

    Serial.println("Lab 2 - I2C protocol!");

    pinMode(SCL, OUTPUT_OPEN_DRAIN); 
    pinMode(SDA, OUTPUT_OPEN_DRAIN); 
    
    digitalWrite(SCL, HIGH);
    digitalWrite(SDA, HIGH);

    setup_power_mgmt();
} 

void loop() {
    
    // ------ Read and convert accel_x, accel_y, and accel_z to XY, XZ, and YZ tilt -------

    // reset each loop
    digitalWrite(SCL, HIGH);
    digitalWrite(SDA, HIGH);

    delayMicroseconds(10);

    // start build i2c message
    uint8_t ax_h = mpuReadRegister(X_ACCEL_15_8);
    uint8_t ax_l = mpuReadRegister(X_ACCEL_7_0);
    uint8_t ay_h = mpuReadRegister(Y_ACCEL_15_8);
    uint8_t ay_l = mpuReadRegister(Y_ACCEL_7_0);
    uint8_t az_h = mpuReadRegister(Z_ACCEL_15_8);
    uint8_t az_l = mpuReadRegister(Z_ACCEL_7_0);

    // combine high+low into signed 16-bit raw values
    int16_t ax_raw = (int16_t)((ax_h << 8) | ax_l);
    int16_t ay_raw = (int16_t)((ay_h << 8) | ay_l);
    int16_t az_raw = (int16_t)((az_h << 8) | az_l);

    // convert to g units (you already do this)
    float accel_x = ax_raw / ACCEL_SCALE_2G;
    float accel_y = ay_raw / ACCEL_SCALE_2G;
    float accel_z = az_raw / ACCEL_SCALE_2G;

    // --- angles that match the lab expectation ---
    float xy_mag = sqrtf(accel_x*accel_x + accel_y*accel_y);

    float XY = -atan2f(accel_z, xy_mag)*RAD_TO_DEG;
    float XZ = atan2f(accel_y, accel_z)*RAD_TO_DEG;
    float YZ = atan2f(accel_x, accel_z)*RAD_TO_DEG;
    
    // print those values to console ...
    Serial.printf("XY angle: %0.2f degrees, XZ angle: %0.2f degrees, YZ angle: %0.2f degrees\n", XY, XZ, YZ);

    delay(1000); 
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
