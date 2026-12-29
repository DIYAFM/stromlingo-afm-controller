byte j;
int y = 0;
int i = 0;
char val;
byte direc = 2;
int freq_gap = 91;
int startX = 0;
int startY = 0;
int gap = 0;
int point = 256;

char inputfx[4];
char tempfx;
byte maxDigitfx = 3;
int maxfx = 255;

char inputfy[4];
char tempfy;
byte maxDigitfy = 3;
int maxfy = 255;

char inputgap[4];
char tempgap;
byte maxDigitgap = 3;
int maxgap = 128;

char inputpoint[6];
char temppoint;
byte maxDigitpoint = 5;
int maxpoint = 11;

int con;

float sf = 100000;

int fes[256];
int color;
int fes_stop;
int fes_signal;
float delay_time_us;
unsigned int delay_time = 1400;
/*
 * @author Jen-Hung Wang
 */


const int DACX[] = {A0,A1,A2,A3,A4,A5,10,11}; //PC0,..,PC5,PB2,PB3
const int DACY[] = {2,3,4,5,6,7,8,9}; //PD2,..,PD7,PB0,PB1

void setDACx(uint8_t val){
  uint8_t tmp = (PORTB&0xF3) | (((val>>4)&0x0C));
  PORTC =  (PORTC&0xC0) | (val&0x3F);
  PORTB =  tmp;
}

void setDACy(uint8_t val){
  uint8_t tmp = (PORTB&0xFC) | (((val>>6)&0x03));
  PORTD =  (PORTD&0x3) | ((val&0x3F)<<2);
  PORTB =  tmp;
}

void initDAC(const int dac[]){
  for(int i=0;i<8;++i){
    pinMode(dac[i], OUTPUT);
    digitalWrite(dac[i],LOW);
  }
}

void setup() {
  initDAC(DACX);  
  initDAC(DACY); 
  //pinMode(A0, INPUT); 
  Serial.begin(115200);
}

void loop() {
  if (Serial.available()){
    val = Serial.read();
    
    switch(val) {
      case 'p' :
         j = 0; //count reset;
        while ((temppoint = Serial.read()) != '\n') {
          if (temppoint >= '0' && temppoint <= '9' && j < maxDigitpoint) { 
            inputpoint[j] = temppoint;
            j++;
          }
        }
        inputpoint[j] = '\0';
        delay_time_us = 1.0e9/(float)atoi(inputpoint);
        //delay_time_us = 1.0e9/200.0;
        delay_time_us -= 150000.0; //delaytime of retrace
        delay_time_us /= 256.0; //delay per pixel
        delay_time = (delay_time_us>16383) ? 16383 : (unsigned int)delay_time_us;//delay_time_us;//(int)scan_delay_us; 
        //if (delay_time > maxpoint) delay_time = maxpoint;
        break;
        
      case 'x' :
         j = 0; //count reset;
        while ((tempfx = Serial.read()) != '\n') {
          if (tempfx >= '0' && tempfx <= '9' && j < maxDigitfx) { 
            inputfx[j] = tempfx;
            j++;
          }
        }
        inputfx[j] = '\0';
        startX = atoi(inputfx); 
        if (startX > maxfx) startX = maxfx;
        break;
         
      case 'y' :
         j = 0; //count reset;
        while ((tempfy = Serial.read()) != '\n') {
          if (tempfy >= '0' && tempfy <= '9' && j < maxDigitfy) { 
            inputfy[j] = tempfy;
            j++;
          }
        }
        inputfy[j] = '\0';
        startY = atoi(inputfy); 
        if (startY > maxfy) startY = maxfy;
         break;

      case 'g' :
         j = 0; //count reset;
        while ((tempgap = Serial.read()) != '\n') {
          if (tempgap >= '0' && tempgap <= '9' && j < maxDigitgap) { 
            inputgap[j] = tempgap;
            j++;
          }
        }
        inputgap[j] = '\0';
        gap = atoi(inputgap); 
        if (gap > maxgap) gap = maxgap;
         break;

      case 'u':
        direc = 0;
        break;
      case 'e':
        direc = 2;
        setDACx(0);
        setDACy(0);
        break;
    }
    if (direc == 0){
      Serial.print('a');
    }
  }
    if (direc == 0){
      //PORTC = startY;
      setDACx(0);
      delay(1);
      for (i = 0; i < 256; i++){
        setDACx(i);
        delayMicroseconds(delay_time);
        fes[i] = analogRead(A6);
      }
      startY += gap;
      setDACy(startY);
      delay(1);
      for (i = 255, con = 0; i >= 0; i -= gap, con += gap){
        setDACx(i);
        color = fes[con];
        Serial.println(color);
        delayMicroseconds(390);
      }

    }

    else {
      fes_signal = analogRead(A6);
      Serial.println(fes_signal);
      delay(10);
    }
}
