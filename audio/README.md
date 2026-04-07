# Audio 

There are 100 LEDs on the board
* connected in row-major order  
* the upper-left corner is LED 0, the
* lower-right corner is LED 99). 
* lighting up the LEDs in order from **0 to 99 according to the audio magnitude** and also setting their color to indicate the
magnitude.
Audio visualization is generally performed using a log-scale plot, .i.e. the magnitude is shown as
```python
log(duty cycle/256)
```
which for duty cycles 1 to 255 gives a range of -5.5 to 0. Each of the 100 LEDs can
represent a range of 1.1 starting at -5.5.

*To make the visualization more dynamic, set the colors of all the LEDs according to the amplitude. You
can use your own approach for this or use the colormap below:*
<img src="media/rgb.png" width=300px\>

## LEDC and RET
The **RMT** (remote control) peripheral generates a signal consisting of bits that are each represented as a time duration spent at logic-1 followed by a time duration spent at logic-0. 
The **LEDC** peripheral generates a PWM signal that is preconfigured with a specific frequency

## GPIO Matrix
The GPIO matrix selects one of the 184 ESP32-S3’s internal peripheral signals to route to each of the 45
user-programmable GPIO pins. Thus, there are 45 GPIO_FUNCn_OUT_SEL_CFG_REG registers (where n
is 0 to 44), each corresponding to a GPIO pin and each containing a field called GPIO_FUNC_OUT_SEL
for selecting the pin’s function.
Setting GPIO_FUNC_OUT_SEL to 256 allows the pin to be controlled via soware, allowing for “bit
banged” functionality, while setting it to 81 selects the RMT peripheral and setting it to 73 selects the
LEDC peripheral.
Likewise, the GPIO_FUNCn_OUT_SEL_CFG_REG register for each of the 45 pins has its own address,
shown below for this lab.
<img src="media/gpio1.png" width=300px>

## Programming the RMT Output Data
RMT RAM is divided into eight blocks of 48 words each, one block per channel. Each word holds
transmission data in the following format:
Copyright 2026 Jason D. Bakos and Alex Anderson-McLeod 7
PWM Audio/Addressable LEDs Due: Friday, Apr. 10, 2026 CSCE491: Systems Engineering
Figure 7: RMT RAM
The level is either 0 or 1, and the period is given in clock cycles. For example, an entry containing the
values “0, 5, 1, 10” should cause the output to go low for 5 cycles and then high for 10 cycles. The RMT
will stop reading data when it encounters a word where one of the periods is 0

### Steps for setting up the RMT
 The RMT RAM contains enough entries for 384 pulses, although we recommend using the soware to
update the RMT RAM aer every 24 bits are transmitted (e.g. aer configuring each LED). This way, the
soware will write 24 entries plus a zero termination into the RMT RAM, trigger the RMT to transmit,
perform other tasks during the 30 us required for the transmission, and then repeat to setup the next
LED. Aer all LEDs are set up, the soware will pause for at least 50 us to cause all LEDs to re-enter the
“accept” state.
To perform a transmission:
(1) write 24 entries in the RMT RAM,
(2) write zero termination in the 25th entry in the RMT RAM,
(3) set CONF_UPDATE (bit 24) to 1 in the RMT_CH0_CONF0_REG register,
(4) set RMT_TX_STA