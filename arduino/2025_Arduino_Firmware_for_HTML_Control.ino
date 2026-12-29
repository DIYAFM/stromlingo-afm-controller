byte direc = 2;
int startX = 0;
int startY = 0;
int gap = 1;
unsigned int delay_time = 1400;
int fes[256];

const int maxfx = 255;
const int maxfy = 255;
const int maxgap = 128;

const int DACX[] = {10,11,A0,A1,A2,A3,A4,A5}; //PB2,PB3,PC0,..,PC5
const int DACY[] = {8,9,2,3,4,5,6,7}; //PB0,PB1,PD2,..,PD7

void setDACy(uint8_t val){
  PORTC = (PORTC&0xC0) | (val>>2);
  PORTB = (PORTB&0xF3) | ((val&1)<<3)| ((val&2)<<1);
}

void setDACx(uint8_t val){
  PORTD =  (PORTD&0x3) | (val&0xFC);
  //PORTD =  (PORTD&0x3) | (val&0x04);
  PORTB =  (PORTB&0xFC)| (val&0x03);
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
  Serial.begin(9600);
  Serial.setTimeout(100);
}

void loop() {
  int i,j,p;
  int fes_signal;
  char rx;
  float delay_time_us;
  
  if (Serial.available()){
    
    rx = Serial.read();
    if(rx=='\n')
      return;
      
    switch(rx) {
      case 'p' :
        delay_time_us = 1.0e9/(float)Serial.parseInt();
        delay_time_us -= 150000.0; //delaytime of retrace
        delay_time_us /= 256.0; //delay per pixel
        delay_time = (delay_time_us>16383) ? 16383 : (unsigned int)delay_time_us;
        break;
        
      case 'x' :
        startX = Serial.parseInt(); 
        if (startX > maxfx) 
          startX = maxfx;
        break;
         
      case 'y' :
        startY = Serial.parseInt();
        if (startY > maxfy) 
          startY = maxfy;
         break;

      case 'g' :
        gap = Serial.parseInt();
        if (gap > maxgap) 
          gap = maxgap;
        break;

      case 'u':
        direc = 0;
        Serial.println('a'); //Indicate Image Start
        return;
      case 'e':
        direc = 2;
        setDACx(0);
        setDACy(0);
        break;
      default:
        Serial.print("unexpected:");
        Serial.println(int(rx));
    }
  }
    
  if (direc == 0){
    setDACx(0);
    delay(50);
    for (i = 0; i < 256; i++){
      setDACx(i);
      delayMicroseconds(delay_time);
      fes[i] = analogRead(A6);
    }
    startY += gap;
    setDACy(startY);
    
    for (i = 256, j = 0; i > 0; i -= gap, j += gap){
      setDACx(i);
      Serial.println(fes[j]);
      delayMicroseconds(50);
    }
    
    
  } else {
    fes_signal = analogRead(A6);
    Serial.println(fes_signal);    
    delay(50);
  }
}
