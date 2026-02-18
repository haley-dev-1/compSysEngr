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
#define PWR_MGMT_REG 0x6B // todo: for this lab, we must set the resister go 0 on startup.

// table 4: MPU6050 Accelerometer data registers
#define X_ACCEL_15_8 0x3B // ladder bits of X
#define X_ACCEL_7_0 0x3C //  lesser bits of X
#define Y_ACCEL_15_8 0x3D //  ladder bits of Y
#define Y_ACCEL_7_0 0x3E //  lesser bits of Y 
#define Z_ACCEL_15_8 0x3F // ladder bits of Z
#define Z_ACCEL_7_0 0x40 // lesser bits of Z

// This probably won't work but im curious how to get both parts of accel in one piece, the twos complement thing from the doc is prolly the documnt but I no wanna :(




/* You can pulse the clock on this pin using the following code:
1 digitalWrite(SCL, HIGH);
2 delayMicroseconds(10);
3 digitalWrite(SCL, LOW); */

void i2c_start(void){ // start sequence 
  pinMode(SDA, OUTPUT_OPEN_DRAIN);
  pinMode(SCL, OUTPUT_OPEN_DRAIN);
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
  digitalWrite(SCL, HIGH); 
  delayMicroseconds(10);
  digitalWrite(SDA, HIGH);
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

  pinMode(SDA, OUTPUT_OPEN_DRAIN);
  if(ack) digitalWrite(SDA, LOW);
  else digitalWrite(SDA, HIGH); 
  digitalWrite(SCL, HIGH);
  delayMicroseconds(5);      // give time to send bit 
  digitalWrite(SCL,LOW); 
  delayMicroseconds(5);

  pinMode(SDA, INPUT_PULLUP);
  return data;
}


// adding some delays here since the writes have kinda undefined behavior
bool write(unsigned char data){
  char value;// just on or off 
    for(value=8; value; value--) {
      if(data & 0x80) digitalWrite(SDA, HIGH);
      else digitalWrite(SDA, LOW);
      
      delayMicroseconds(5);
      digitalWrite(SCL, HIGH);
      delayMicroseconds(5);
      data <<= 1;
      digitalWrite(SCL, LOW);
      delayMicroseconds(5);
  }
  
  pinMode(SDA, INPUT_PULLUP);
  digitalWrite(SCL, HIGH);
  delayMicroseconds(5);
  data = digitalRead(SDA);          // possible ACK bit
  digitalWrite(SCL, LOW);
  pinMode(SDA, OUTPUT_OPEN_DRAIN);
  return data;
}

void setup() {
    printf("Lab 2 - I2C protocol!");
    
    Serial.begin(115200);
    delayMicroseconds(150);

    pinMode(SDA, OUTPUT_OPEN_DRAIN);
    pinMode(SCL, OUTPUT_OPEN_DRAIN);

    digitalWrite(SCL, HIGH); 
    digitalWrite(SDA, HIGH);
    setup_power_mgmt();
    delay(100); // allow some time for the IMU to 'wake up' 
} 

// arduino has to have a loop, I guess its like a main for c++
void loop() {

  // clean bus before cycle and read so no junk readings
    digitalWrite(SCL, HIGH);
    digitalWrite(SDA, HIGH);
    delayMicroseconds(10);

    i2c_start();
    write(MPU_ADDR << 1);        // write mode
    write(X_ACCEL_15_8);         // starting at 0x3B
    i2c_stop();
// x acceleration is split via two 8 bit registers, I think the rubric hints at using 2's complement to express this in one 8 bit number 
// this will also have to be constantly calculated

// running into some issues with timing and junk readings happening after a certain number of cycles so adding some delay around to get timing right 
    delayMicroseconds(10);

    i2c_start();
    write((MPU_ADDR << 1) | 1);  // read mode
    int16_t accel_x = (int16_t)((receive(1) << 8) | receive(1));
    int16_t accel_y = (int16_t)((receive(1) << 8) | receive(1));
    int16_t accel_z = (int16_t)((receive(1) << 8) | receive(0)); // NACK on last
    i2c_stop(); //XY, XZ, and YZ tilt -------

    // Calculate angles
    float XY = atan2(accel_x, accel_y) * RAD_TO_DEG;
    float XZ = atan2(accel_x, accel_z) * RAD_TO_DEG;
    float YZ = atan2(accel_y, accel_z) * RAD_TO_DEG;

    Serial.printf("XY: %.2f  XZ: %.2f  YZ: %.2f degrees\n", XY, XZ, YZ);
    // print those values to console ...
    
    delay(1000); // "repeat every 1 second" per Measuring angle part of rubric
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
• (10) Demo
*/
