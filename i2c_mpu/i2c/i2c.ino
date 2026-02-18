/* In this lab we will use the Arduino IDE’s I/O abstraction, i.e. the pinMode() and digitalWrite()
functions, as opposed to low-level programming of the esp32 GPIO matrix and IO MUX. Also, assign
constants to assign the pins we use for the I2C channel to the MPU-6050, pins 21 and 22. */
#include<stdio.h>
#include<Arduino.h>
#include<math.h>

// pins required
// do we have to digital write these? 
#define SCL 1
#define SDA 2


#define SCL_IN digitalRead(SCL) 
#define SDA_IN digitalRead(SDA)

// relevant registers
#define MPU_ADDR 0x68

// power management register for MPU 6050
#define PWR_MGMT_REG 0x68 // todo: for this lab, we must set the resister go 0 on startup.

// table 4: MPU6050 Accelerometer data registers
#define X_ACCEL_15_8 0x3B // ladder bits of X
#define X_ACCEL_7_0 0x3C //  lesser bits of X
#define Y_ACCEL_15_8 0x3D //  ladder bits of Y
#define Y_ACCEL_7_0 0x3E //  lesser bits of Y 
#define Z_ACCEL_15_8 0x3F // ladder bits of Z
#define Z_ACCEL_7_0 0x3E // lesser bits of Z

/* You can pulse the clock on this pin using the following code:
1 digitalWrite(SCL, HIGH);
2 delayMicroseconds(10);
3 digitalWrite(SCL, LOW); */

void i2c_start(void){ // start sequence 
  digitalWrite(SDA, HIGH);       
  delayMicroseconds(10);
  digitalWrite(SCL, HIGH); 
  delayMicroseconds(10);
  digitalWrite(SDA, LOW); 
  delayMicroseconds(10);
  digitalWrite(SCL, LOW); 
  delayMicroseconds(10);
}

void i2c_stop(void) // stop bit sequence
{
  digitalWrite(SDA, LOW);           
  delayMicroseconds(10);
  digitalWrite(SCL, LOW); 
  delayMicroseconds(10);
  digitalWrite(SDA, LOW);
  delayMicroseconds(10);
}

void setup_power_mgmt() {

    // --- per lab instructions: write the power management (PWR_MGMT_REG) register to 0 ----
    i2c_start(); // starts tarnsaction
    write(MPU_ADDR << 1);   // write mode (r/w = 0 means a "write" in i2c)
    write(PWR_MGMT_REG); // 9-16: master sends register address (0x6B: PWR_MGMT_REG)
    write(0x00); // 18-25 master sends 0 to slave 
    i2c_stop();  // stop transaction

    return;
}

unsigned char receive(char ack){
char value, data=0;
  pinMode(SDA, INPUT_PULLUP); // let slave control
   
  for(value=0; value<8; value++) {
    data <<= 1;
    do {
      digitalWrite(SCL, HIGH); 
    }
    
    while(digitalRead(SCL)==LOW);  // help with timing 
    delayMicroseconds(5);
    if(digitalRead(SDA)) data |= 1;
    digitalWrite(SCL, LOW); 
  } 

  pinMode(SDA, OUTPUT);
  if(ack) digitalWrite(SDA, LOW);
  else digitalWrite(SDA, HIGH); 
  digitalWrite(SCL, HIGH);
  delayMicroseconds(5);      // give time to send bit 
  digitalWrite(SCL,LOW); 

  pinMode(SDA, INPUT_PULLUP);
  return data;
}

bool write(unsigned char data){
  char value;
  static bool data2; // just on or off 
    for(value=8; value; value--) {
      if(data2&0x80) digitalWrite(SDA, HIGH);
      else digitalWrite(SDA, LOW);
      
      digitalWrite(SCL, HIGH);
      data2 <<= 1;
      digitalWrite(SCL, LOW);
  }
  
  pinMode(SDA, INPUT_PULLUP);
  digitalWrite(SCL, HIGH);
  delayMicroseconds(5);
  data2 = digitalRead(SDA);          // possible ACK bit
  digitalWrite(SCL, LOW);
  return data2;
}

void setup() {
    printf("Lab 2 - I2C protocol!");

    Serial.begin(115200);
    delayMicroseconds(150);

    pinMode(SDA, OUTPUT_OPEN_DRAIN);
    pinMode(SCL, OUTPUT_OPEN_DRAIN);
    digitalWrite(SCL, HIGH); 
    digitalWrite(SDA, HIGH);
} 

/* void loop() {
    
    // ------ Read and convert accel_x, accel_y, and accel_z to XY, XZ, and YZ tilt -------

    // continuous reading of X,Y,Z x2 registers shall occur here...

    // continuous angle computations will occur here...
    atan2(accel_x, accel_y) to compute the angle in radians that 
    the X-Y plan is tiled, relative to vertical (pointing up). 
    You can multiply this value by the built-in constant 
    RAD_TO_DEG to convert to degrees 
    XY = atan2(accel_x, accel_y);
    XZ = atan2(accel_x, accel_z);
    ZY = atan2(accel_x, accel_y); 

    // print those values to console ...
    
    sleep(1000); // "repeat every 1 second" per Measuring angle part of rubric
} */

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
