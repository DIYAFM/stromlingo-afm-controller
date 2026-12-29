#define SERIAL_TX_BUFFER_SIZE 128

#define SINE_SCAN_MODE

const int maxfx = 255;
const int maxfy = 255;
const int maxgap = 128;

const uint8_t major_version = 0;
const uint8_t minor_version = 4;

const int DACX[] = {10,11,A0,A1,A2,A3,A4,A5}; //PB2,PB3,PC0,..,PC5
const int DACY[] = {8,9,2,3,4,5,6,7}; //PB0,PB1,PD2,..,PD7

#ifdef SINE_SCAN_MODE
const unsigned int ref_line[256] ={53030, 18968, 13439, 10994, 9540, 8550, 7821, 7255, 6800, 6424, 6107, 5835, 5598, 5389, 5204, 5038, 
                                    4888, 4752, 4628, 4514, 4409, 4312, 4222, 4138, 4060, 3986, 3917, 3852, 3791, 3734, 3679, 3627, 
                                    3578, 3531, 3487, 3445, 3404, 3366, 3329, 3293, 3259, 3227, 3196, 3166, 3137, 3109, 3083, 3057, 
                                    3032, 3008, 2985, 2963, 2942, 2921, 2901, 2882, 2863, 2845, 2828, 2811, 2794, 2778, 2763, 2748, 
                                    2734, 2720, 2706, 2693, 2680, 2668, 2656, 2644, 2633, 2622, 2612, 2601, 2591, 2582, 2572, 2563, 
                                    2554, 2546, 2538, 2530, 2522, 2514, 2507, 2500, 2493, 2487, 2480, 2474, 2468, 2462, 2457, 2452, 
                                    2446, 2441, 2437, 2432, 2428, 2423, 2419, 2416, 2412, 2408, 2405, 2402, 2399, 2396, 2393, 2391, 
                                    2388, 2386, 2384, 2382, 2380, 2379, 2377, 2376, 2375, 2374, 2373, 2372, 2371, 2371, 2371, 2371, 
                                    2371, 2371, 2371, 2371, 2372, 2373, 2374, 2375, 2376, 2377, 2379, 2380, 2382, 2384, 2386, 2388, 
                                    2391, 2393, 2396, 2399, 2402, 2405, 2408, 2412, 2416, 2419, 2423, 2428, 2432, 2437, 2441, 2446, 
                                    2452, 2457, 2462, 2468, 2474, 2480, 2487, 2493, 2500, 2507, 2514, 2522, 2530, 2538, 2546, 2554, 
                                    2563, 2572, 2582, 2591, 2601, 2612, 2622, 2633, 2644, 2656, 2668, 2680, 2693, 2706, 2720, 2734, 
                                    2748, 2763, 2778, 2794, 2811, 2828, 2845, 2863, 2882, 2901, 2921, 2942, 2963, 2985, 3008, 3032, 
                                    3057, 3083, 3109, 3137, 3166, 3196, 3227, 3259, 3293, 3329, 3366, 3404, 3445, 3487, 3531, 3578, 
                                    3627, 3679, 3734, 3791, 3852, 3917, 3986, 4060, 4138, 4222, 4312, 4409, 4514, 4628, 4752, 4888, 
                                    5038, 5204, 5389, 5598, 5835, 6107, 6424, 6800, 7255, 7821, 8550, 9540, 10994, 13439, 18968, 53030};
static unsigned int line_delay[256];

void set_scan_speed(float sec_per_line){
  for(int i=0;i<256;++i){
    line_delay[i] = (unsigned int)(ref_line[i] * sec_per_line / 2.0)  ;
  }
}

void do_scan_delay(const uint8_t index){
  delayMicroseconds(line_delay[index]);
}
#else
unsigned int delay_time = 1400;

void set_scan_speed(float sec_per_line){
  float delay_time_us;
  //delay_time_us = 1.0e9/(float)Serial.parseInt();
  delay_time_us = 1.0e6*sec_per_line;
  delay_time_us -= 150000.0; //delaytime of retrace
  delay_time_us /= 256.0; //delay per pixel
  delay_time = (delay_time_us>16383) ? 16383 : (unsigned int)delay_time_us;
}
#endif

uint8_t direc = 2;
uint8_t startY=0,startX = 0;
uint8_t gap;

int fes[256];


void setDACy(uint8_t val){
  PORTC = (PORTC&0xC0) | (val>>2);
  PORTB = (PORTB&0xF3) | ((val&1)<<3)| ((val&2)<<1);
}

void setDACx(uint8_t val){
  PORTD =  (PORTD&0x3) | (val&0xFC);
  PORTB =  (PORTB&0xFC)| (val&0x03);
}

void initDAC(const int dac[]){
  for(int i=0;i<8;++i){
    pinMode(dac[i], OUTPUT);
  }
}

void setup() {
  initDAC(DACX);  
  initDAC(DACY); 
#ifdef SINE_SCAN_MODE
  set_scan_speed(0.5);
#endif
  Serial.begin(115200);
  Serial.setTimeout(100);
}

void loop() {
  int i,j,p;
  int fes_signal;
  char rx;
  
  
  if (Serial.available()){
    
    rx = Serial.read();
    if(rx=='\n')
      return;
      
    switch(rx) {
      case 'p' :
        set_scan_speed((1000.0/(float)Serial.parseInt()));
        break;
        
      case 'x' :
        startX = (uint8_t)Serial.parseInt(); 
        if (startX > maxfx) 
          startX = maxfx;
        break;
         
      case 'y' :
        startY = (uint8_t)Serial.parseInt();
        if (startY > maxfy) 
          startY = maxfy;
         break;

      case 'g' :
        gap = (uint8_t)Serial.parseInt();
        if (gap > maxgap) 
          gap = maxgap;
        break;

      case 'u':
        direc = 0;
        setDACx(0);
        setDACy(0);
        startY =0;
        Serial.println('a'); //Indicate Image Start
        return;
      case 'v':
        Serial.print("v");
        Serial.print(major_version);
        Serial.print(".");
        Serial.println(minor_version);
        break;
      case 'e':
        direc = 2;

        break;
      default:
        Serial.print("unexpected:");
        Serial.println(int(rx));
    }
  }
    
  if (direc == 0){
    delay(1);
    
    //Forward scan
    for (i = 0; i < 256; i++){
      setDACx(i);
#ifdef SINE_SCAN_MODE      
      do_scan_delay(i);
#else
      delayMicroseconds(delay_time);
#endif

      fes[i] = analogRead(A6);
    }
    
    //next line
    setDACy(startY++);    
    if(startY==0){
      direc = 1;
    }
    //Backward data transmission
    for (i=0; i<256; i++){
      setDACx(255-i);
      Serial.print(fes[i]);
      
      if(i<255){
        Serial.print(' ');
      }else{
        Serial.print("\r\n");
      }
#ifdef SINE_SCAN_MODE      
      do_scan_delay(i);
#else
      delayMicroseconds(500);
#endif      
      
    }

  } else {
    fes_signal = analogRead(A6);
    Serial.println(fes_signal);    
  }
}
