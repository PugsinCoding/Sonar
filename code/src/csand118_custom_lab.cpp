#include "sonar.h"
#include "ST7735.h"
#include "periph.h"
#include "Arduino.h"

//RESET - PIND7
int phases[8] = {0b0001, 0b0011, 0b0010, 0b0110, 0b0100, 0b1100, 0b1000,
0b1001}; //8 phases of the stepper motor step

 unsigned char mode, pos = 0;
 unsigned char left, right, idle = 0;
 unsigned char leftMan, rightMan, idleMan = 0;
 
 unsigned char readVal;
 volatile unsigned long degree = 0; // Shared between Motor and LCD so they NEVER drift!
 volatile uint8_t phase_idx = 0;    
 volatile unsigned long max, min = 0;


#define NUM_TASKS 7

typedef struct _task{
signed char state; //Task's current state
unsigned long period; //Task period
unsigned long elapsedTime; //Time elapsed since last task tick
int (*TickFct)(int); //Task tick function
} task;

task tasks[NUM_TASKS];

const unsigned long TASK1_PERIOD = 50; // LCD updates every 50 ms
const unsigned long TASK2_PERIOD = 5;  // Motor steps
const unsigned long TASK3_PERIOD = 50; // Sonar reads every 50 ms
const unsigned long TASK4_PERIOD = 5;  // Joystick
const unsigned long TASK5_PERIOD = 50; //Mode Button
const unsigned long TASK6_PERIOD = 50; //Position Button
const unsigned long GCD_PERIOD   = 5;  // 2 divides 50 and 2 evenly!

enum LCD_STATES {LCD_INIT, LCD_DISPLAYAUTO_UP, LCD_DISPLAYAUTO_DOWN} LCD_STATE;
int TickFct_LCD(int state);

enum AUTO_STATES {AUTO_INIT, AUTO_DOWN, AUTO_CLOCK, AUTO_COUNTER} AUTO_STATE;
int TickFct_AUTO (int state);

enum MAN_STATES {MAN_INIT, MAN_DOWN, MAN_CLOCK, MAN_COUNTER} MAN_STATE;
int TickFct_MAN (int state);

enum SONAR_STATES {SONAR_INIT, SONAR_DELAY, SONAR_READ} SONAR_STATE;
int TickFct_SONAR (int state);

enum STICK_STATES {STICK_INIT, STICK_DISABLED, STICK_XLEFT, STICK_XRIGHT, STICK_Y} STICK_STATE;
int TickFct_STICK (int state);

enum MODE_STATES {MODE_INIT, AUTO, MANP, MAN, AUTOP} MODE_STATE;
int TickFct_MODE (int state);

enum POS_STATES {POS_INIT, HALF, QUARTP, QUART, HALFP} POS_STATE;
int TickFct_POS (int state);

void TimerISR() {
  for ( unsigned int i = 0; i < NUM_TASKS; i++ ) { // Iterate through each task in the task array
    if ( tasks[i].elapsedTime == tasks[i].period ) { // Check if the task is ready to tick
    tasks[i].state = tasks[i].TickFct(tasks[i].state); // Tick and set the next state for this task
    tasks[i].elapsedTime = 0; // Reset the elapsed time for the next tick
    }
  tasks[i].elapsedTime += GCD_PERIOD; // Increment the elapsed time by GCD_PERIOD
  }
}

int TickFct_POS(int state) {
  static unsigned char i = 0;
  uint8_t btn_pressed = (PINC >> 2) & 0x01; // 1 when pressed, 0 when released

  switch (POS_STATE) {
    case POS_INIT:
      POS_STATE = HALF;
      state = HALF;
      i = 0;
      pos = 0;
      min = 0;
      max = 2048;
      break;
    
    case HALF: // 180-degree mode (0..2048)
      if (btn_pressed) {
        i++;
        if (i >= 2) { // Held for 100 ms -> valid press
          i = 0;
          POS_STATE = QUARTP;
          state = QUARTP;
        }
      } else {
        i = 0;
      }
      break;

    case QUARTP: // Lock a 90-degree (1024-step) window right at current `degree`!
      if (!btn_pressed) {
        i++;
        if (i >= 2) {
          i = 0;
          if (degree > 1024) {
            max = degree;
            min = degree - 1024;
          } else {
            min = 0;
            max = 1024;
          }
          POS_STATE = QUART;
          state = QUART;
        }
      } else {
        i = 0;
      }
      break;

    case QUART: // 90-degree mode (min..max = 1024 steps)
      if (btn_pressed) {
        i++;
        if (i >= 2) {
          i = 0;
          POS_STATE = HALFP;
          state = HALFP;
        }
      } else {
        i = 0;
      }
      break;

    case HALFP: // Restore full 180-degree range without jumping `degree`!
      if (!btn_pressed) {
        i++;
        if (i >= 2) {
          i = 0;
          min = 0;
          max = 2048;
          POS_STATE = HALF;
          state = HALF;
        }
      } else {
        i = 0;
      }
      break;

    default:
      POS_STATE = HALF;
      state = HALF;
      break;
  }

  switch (POS_STATE) {
    case HALF:
    case HALFP:
      pos = 0;
      min = 0;
      max = 2048;
      break;
    case QUART:
    case QUARTP:
      pos = 1;
      break;
    default:
      break;
  }

  return state;
}

int TickFct_MODE (int state){
  uint8_t btn_pressed = (PINC >> 1) & 0x01;
  static unsigned char i;
  switch(MODE_STATE){
    case MODE_INIT:
      MODE_STATE = AUTO;
      state = AUTO;
      i = 1;
      mode = 0;
      break;
    case AUTO:
      if(btn_pressed && i > 2){
        Serial.println("MANP");
        MODE_STATE = MANP;
        state = MANP;
      }
      else{
        i++;
        MODE_STATE = AUTO;
        state = AUTO;
      }
      break;
    case MANP:
      if(!btn_pressed){
        Serial.println("MAN");
        i = 1;
        MODE_STATE = MAN;
        state = MAN;
      }
      else{
        MODE_STATE = MANP;
        state = MANP;
      }
      break;
    case MAN:
      if(btn_pressed && i > 2){
        Serial.println("AUTOP");
        MODE_STATE = AUTOP;
        state = AUTOP;
      }
      else{
        i++;
        MODE_STATE = MAN;
        state = MAN;
      }
      break;
    case AUTOP:
      if(!btn_pressed){
        Serial.println("AUTO");
        i = 1;
        MODE_STATE = AUTO;
        state = AUTO;
      }
      else{
        MODE_STATE = AUTOP;
        state = AUTOP;
      }
      break;
    default:
      break;
  }
  switch(MODE_STATE){
    case MODE_INIT:
      break;
    case AUTO:
      mode = 0;
      break;
    case AUTOP:
      break;
    case MAN:
      mode = 1;
      break;
    case MANP:
      break;
    default:
      break;
  }
  return state;
}

int TickFct_LCD (int state){
  static uint16_t prevAngle = 0;
  const unsigned short length = 0x7E; 
  const unsigned short green = 0x07E0;
  const unsigned short red = 0x001F;
  const unsigned short black = 0x0000;
  const unsigned short blue = 0xF800;
  static unsigned short detected = green;
    
    // Sync angle directly to the motor's true 0..2048 steps!
  int16_t angle = (degree * 180UL) / 2048UL;
  if (angle > 180) angle = 180;
  
  // 1. State Transitions (same 3 states your course expects!)
  switch (LCD_STATE) {
    case LCD_INIT:
      LCD_STATE = LCD_DISPLAYAUTO_UP;
      state = LCD_DISPLAYAUTO_UP;
      break;
    case LCD_DISPLAYAUTO_UP:
      if (angle >= 180) {
        LCD_STATE = LCD_DISPLAYAUTO_DOWN;
        state = LCD_DISPLAYAUTO_DOWN;
      } else {
        LCD_STATE = LCD_DISPLAYAUTO_UP;
        state = LCD_DISPLAYAUTO_UP;
      }
      break;
    case LCD_DISPLAYAUTO_DOWN:
      if (angle <= 0) {
        LCD_STATE = LCD_DISPLAYAUTO_UP;
        state = LCD_DISPLAYAUTO_UP;
      } else {
        LCD_STATE = LCD_DISPLAYAUTO_DOWN;
        state = LCD_DISPLAYAUTO_DOWN;
      }
      break;
    default:
      break;
  }

  if(mode == 0){
    readVal < 15 ? detected = red : detected = green;
    if(angle != prevAngle){
      if(detected == green){
        Draw_Polar_Line(prevAngle, length, black);
      }
    }
  }

  if(mode == 1){
    readVal < 15 ? detected = red : detected = blue;
    if(angle != prevAngle){
      if(detected == blue){
        Draw_Polar_Line(prevAngle, length, black);
      }
    }
  }

  switch(LCD_STATE){
    case LCD_INIT:
      break;
    case LCD_DISPLAYAUTO_UP:
      Draw_Polar_Line(angle, length, detected);
      prevAngle = angle;
      break;
    case LCD_DISPLAYAUTO_DOWN :
      Draw_Polar_Line(angle, length, detected);
      prevAngle = angle;
      break;
    default:
      break;
  }
  
  return state;
}

int TickFct_SONAR (int state){
  static unsigned char boot_counter = 0;
  static unsigned char i = 0;
  switch(SONAR_STATE){
    case SONAR_INIT:
      SONAR_STATE = SONAR_DELAY;
      state = SONAR_DELAY;
      break;
    case SONAR_DELAY:
      if(boot_counter >= 2){
        SONAR_STATE = SONAR_READ;
        state = SONAR_READ;
      }
      else{
        boot_counter++;
        SONAR_STATE = SONAR_DELAY;
        state = SONAR_DELAY;
      }
      break;
    case SONAR_READ:
      SONAR_STATE = SONAR_READ;
      state = SONAR_READ;
      break;
    default:
      break;
  }
  switch(SONAR_STATE){
    case SONAR_DELAY:
      break;
    case SONAR_READ:
      readVal = sonarRead();
      break;
    default:
      break;
  }
  return state;
}

int TickFct_AUTO(int state) {
  switch (AUTO_STATE) {
    case AUTO_INIT:
      degree = 0;
      phase_idx = 0;
      right = 0;
      left = 1;
      min = 0;
      max = 2048;
      AUTO_STATE = AUTO_DOWN;
      state = AUTO_DOWN;
      break;

    case AUTO_DOWN:
      if (mode == 0) {
        AUTO_STATE = AUTO_COUNTER;
        state = AUTO_COUNTER;
      } else {
        AUTO_STATE = AUTO_DOWN;
        state = AUTO_DOWN;
      }
      break;

    case AUTO_COUNTER:
      if (mode == 1) {
        AUTO_STATE = AUTO_DOWN;
        state = AUTO_DOWN;
      } else if (left == 1) {
        AUTO_STATE = AUTO_COUNTER;
        state = AUTO_COUNTER;
      } else {
        AUTO_STATE = AUTO_CLOCK;
        state = AUTO_CLOCK;
      }
      break;

    case AUTO_CLOCK:
      if (mode == 1) {
        AUTO_STATE = AUTO_DOWN;
        state = AUTO_DOWN;
      } else if (left == 1) {
        AUTO_STATE = AUTO_COUNTER;
        state = AUTO_COUNTER;
      } else {
        AUTO_STATE = AUTO_CLOCK;
        state = AUTO_CLOCK;
      }
      break;

    default:
      break;
  }

  switch (AUTO_STATE) {
    case AUTO_INIT:
    case AUTO_DOWN:
      break;

    case AUTO_COUNTER: // Sweeps LEFT up to `max`
      PORTD = (PORTD & 0x87) | ((phases[phase_idx] & 0x0F) << 3);
      if (degree >= max) {
        left = 0;
        right = 1;
      } else {
        if (phase_idx == 0) { phase_idx = 7; }
        else { phase_idx--; }
        degree++;
      }
      break;

    case AUTO_CLOCK: // Sweeps RIGHT down to `min`
      PORTD = (PORTD & 0x87) | ((phases[phase_idx] & 0x0F) << 3);
      if (degree <= min) {
        right = 0;
        left = 1;
      } else {
        if (phase_idx == 7) { phase_idx = 0; }
        else { phase_idx++; }
        degree--;
      }
      break;
    default:
      break;
  }
  return state;
}

int TickFct_MAN(int state) {
  switch (MAN_STATE) {
    case MAN_INIT:
      MAN_STATE = MAN_DOWN;
      state = MAN_DOWN;
      max = 2048;
      min = 0;
      break;

    case MAN_DOWN:
      if (mode == 1 && leftMan == 1 && idleMan == 0) {
        MAN_STATE = MAN_COUNTER;
        state = MAN_COUNTER;
      } else if (mode == 1 && rightMan == 1 && idleMan == 0) {
        MAN_STATE = MAN_CLOCK;
        state = MAN_CLOCK;
      } else {
        MAN_STATE = MAN_DOWN;
        state = MAN_DOWN;
      }
      break;

    case MAN_COUNTER:
      if (mode == 1 && leftMan == 1 && idleMan == 0) {
        MAN_STATE = MAN_COUNTER;
        state = MAN_COUNTER;
      } else if (mode == 1 && rightMan == 1 && idleMan == 0) {
        MAN_STATE = MAN_CLOCK;
        state = MAN_CLOCK;
      } else {
        MAN_STATE = MAN_DOWN;
        state = MAN_DOWN;
      }
      break;

    case MAN_CLOCK:
      if (mode == 1 && rightMan == 1 && idleMan == 0) {
        MAN_STATE = MAN_CLOCK;
        state = MAN_CLOCK;
      } else if (mode == 1 && leftMan == 1 && idleMan == 0) {
        MAN_STATE = MAN_COUNTER;
        state = MAN_COUNTER;
      } else {
        MAN_STATE = MAN_DOWN;
        state = MAN_DOWN;
      }
      break;

    default:
      break;
  }

  switch (MAN_STATE) {
    case MAN_INIT:
    case MAN_DOWN:
      break;

    case MAN_COUNTER: // Joystick LEFT -> up to 180 degrees (2048 steps)
      PORTD = (PORTD & 0x87) | ((phases[phase_idx] & 0x0F) << 3);
      if (degree < max) {
        if (phase_idx == 0) { phase_idx = 7; }
        else { phase_idx--; }
        degree++;
      }
      break;

    case MAN_CLOCK: // Joystick RIGHT -> down to 0 degrees (0 steps)
      PORTD = (PORTD & 0x87) | ((phases[phase_idx] & 0x0F) << 3);
      if (degree > min) {
        if (phase_idx == 7) { phase_idx = 0; }
        else { phase_idx++; }
        degree--;
      }
      break;

    default:
      break;
  }
  return state;
}


int TickFct_STICK (int state){
  uint16_t stickReadX = ADC_read(3);
  
  const uint16_t DEADBAND_LOW  = 400;
  const uint16_t TRIGGER_HIGH  = 650;
  const uint16_t RELEASE_HIGH  = 600;

  switch(STICK_STATE) { 
        case STICK_INIT:
            STICK_STATE = STICK_DISABLED;
            state = STICK_DISABLED;
            left = 1;
            right = idle = 0;
            break;
        
        case STICK_DISABLED:
            if(mode == 1){
              STICK_STATE = STICK_Y;
              state = STICK_Y;
            }
            else{
              STICK_STATE = STICK_DISABLED;
              state = STICK_DISABLED;
            }
            break;
        case STICK_Y:
            if(stickReadX < DEADBAND_LOW) {
                STICK_STATE = STICK_XLEFT;
                state = STICK_XLEFT;
            }
            else if(stickReadX > TRIGGER_HIGH) { 
                STICK_STATE = STICK_XRIGHT;
                state = STICK_XRIGHT;
            }
            else {
                STICK_STATE = STICK_Y;
                state = STICK_Y;
            }
            break;
            
        case STICK_XLEFT:
            if(stickReadX >= DEADBAND_LOW) {
                STICK_STATE = STICK_Y;
                state = STICK_Y;
            }
            else {
                STICK_STATE = STICK_XLEFT;
                state = STICK_XLEFT;
            }
            break;
            
        case STICK_XRIGHT:
            // If the stick drops below 245 (mechanical snap back), return to idle safely!
            if(stickReadX < RELEASE_HIGH) {
                STICK_STATE = STICK_Y;
                state = STICK_Y;
            }
            else if(stickReadX < DEADBAND_LOW) {
                STICK_STATE = STICK_XLEFT;
                state = STICK_XLEFT;
            }
            else {
                STICK_STATE = STICK_XRIGHT;
                state = STICK_XRIGHT;
            }
            break;
          default:
            break;
    }
    switch(STICK_STATE){
      case STICK_INIT:
        break;
      case STICK_DISABLED:
        leftMan = 0; rightMan = 0; idleMan = 1;
        break;
      case STICK_Y:
        idleMan = 1; leftMan = 0; rightMan = 0;
        break;
      case STICK_XLEFT:
        idleMan = 0; leftMan = 1; rightMan = 0;
        break;
      case STICK_XRIGHT:
        idleMan = 0; leftMan = 0; rightMan = 1;
        break;
    }
  return state;
}

int main(){
  DDRD  = 0xF8; 
  PORTD = 0x84; 

  DDRB  = 0x2E;
  PORTB = 0x04; 

  DDRC  = 0x01;
  PORTC = 0x00; 

  int i = 0;
  tasks[i].period = TASK1_PERIOD;
  tasks[i].state = LCD_INIT;
  tasks[i].elapsedTime = tasks[i].period;
  tasks[i].TickFct = &TickFct_LCD;

  i++;

  tasks[i].period = TASK2_PERIOD;
  tasks[i].state = AUTO_INIT;
  tasks[i].elapsedTime = tasks[i].period;
  tasks[i].TickFct = &TickFct_AUTO;

  i++;

  tasks[i].period = TASK2_PERIOD;
  tasks[i].state = MAN_INIT;
  tasks[i].elapsedTime = tasks[i].period;
  tasks[i].TickFct = &TickFct_MAN;

  i++;

  tasks[i].period = TASK3_PERIOD;
  tasks[i].state = SONAR_INIT;
  tasks[i].elapsedTime = tasks[i].period;
  tasks[i].TickFct = &TickFct_SONAR;

  i++;

  tasks[i].period = TASK4_PERIOD;
  tasks[i].state = STICK_INIT;
  tasks[i].elapsedTime = tasks[i].period;
  tasks[i].TickFct = &TickFct_STICK;

  i++;

  tasks[i].period = TASK5_PERIOD;
  tasks[i].state = MODE_INIT;
  tasks[i].elapsedTime = tasks[i].period;
  tasks[i].TickFct = &TickFct_MODE;

  i++;

  tasks[i].period = TASK6_PERIOD;
  tasks[i].state = POS_INIT;
  tasks[i].elapsedTime = tasks[i].period;
  tasks[i].TickFct = &TickFct_POS;

  SPI_INIT();
  Hardware_Init_LCD();
  
  // Draw a 1-pixel white border around the exact (0,0) to (127,127) box
  for (uint8_t i = 0; i < 128; i++) {
      Draw_Pixel(i, 0,   0xFFFF); // Top edge (y = 0)
      Draw_Pixel(i, 127, 0xFFFF); // Bottom edge (y = 127)
      Draw_Pixel(0, i,   0xFFFF); // Left edge (x = 0)
      Draw_Pixel(127, i, 0xFFFF); // Right edge (x = 127)
  }

  Fill_Screen(0x0000);
  Draw_Arcs(0x07E0);
  ADC_init();
  TimerSet(GCD_PERIOD);
  TimerOn();
  Serial.begin(9600);

  while(1){}
  return 0;
}