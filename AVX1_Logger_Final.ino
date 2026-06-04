#include <Wire.h>
#include <SPI.h>
#include <SD.h>
#include <Adafruit_BMP280.h>
#include <Adafruit_MPU6050.h>
#include <Adafruit_Sensor.h>
#include <math.h>
#include <avr/wdt.h>

#define PIN_SD_CS       10
#define PIN_BUZZER       9
#define LOG_INTERVAL_MS 500

// RAM sıfırlansa bile silinmeyen, gücü kesmeyene kadar yaşayan özel bayrak
unsigned char resetMagic __attribute__ ((section (".noinit")));
#define WDT_MAGIC_VAL 0x5A

Adafruit_BMP280  bmp;
Adafruit_MPU6050 mpu;
File             logFile;

float baseAlt,axOff,ayOff,azOff,gxOff,gyOff,gzOff;
unsigned long lastLog,startMs,logCount;
byte fileIndex=1;

void bip(int n){
  for(int i=0;i<n;i++){
    analogWrite(PIN_BUZZER,40);delay(80);
    analogWrite(PIN_BUZZER,0);
    if(i<n-1)delay(120);
  }
}

// Dosya adı oluşturma ameleliğini tek yere topladık
void getFileName(char* f, byte n) {
  if(n == 1) {
    strcpy_P(f, PSTR("LOG.CSV"));
    return;
  }
  f[0]='L'; f[1]='O'; f[2]='G';
  f[3]=(n<10) ? '0'+n : '0'+n/10;
  if(n>=10){ f[4]='0'+n%10; f[5]='.'; f[6]='C'; f[7]='S'; f[8]='V'; f[9]=0; }
  else     { f[4]='.'; f[5]='C'; f[6]='S'; f[7]='V'; f[8]=0; }
}

void writeHeader(){
  logFile.println(F("timestamp,altitude,rel_altitude,temperature,pressure,ax,ay,az,gx,gy,gz,g_force,tilt_angle"));
  logFile.flush();
}

// Eski dosyaya mı eklenecek yoksa yeni mi açılacak karar veren ana fonksiyon
void openLog(bool appendMode){
  char f[13];
  if (appendMode) {
    // Watchdog reset attıysa: SD karttaki en son var olan dosyayı bul
    byte lastExisting = 1;
    for(byte n=1; n<100; n++){
      getFileName(f, n);
      if(SD.exists(f)) lastExisting = n;
      else break;
    }
    getFileName(f, lastExisting);
    logFile = SD.open(f, FILE_WRITE); // FILE_WRITE otomatik olarak son satırdan eklemeye (append) başlar
    fileIndex = lastExisting;
  } else {
    // Yeni güç verildi: Var olmayan ilk boş numarayı bul ve aç
    for(byte n=1; n<100; n++){
      getFileName(f, n);
      if(!SD.exists(f)){
        logFile = SD.open(f, FILE_WRITE);
        fileIndex = n;
        return;
      }
    }
  }
}

void checkAndReopen(){
  if(!logFile){
    fileIndex++;
    char f[13];
    getFileName(f, fileIndex);
    logFile=SD.open(f, FILE_WRITE);
    if(logFile) writeHeader();
  }
}

void setup(){
  pinMode(PIN_BUZZER,OUTPUT);
  analogWrite(PIN_BUZZER,0);

  // Sistemi kilitlenme durumunda Watchdog mu başlattı yoksa yeni fiş mi takıldı kontrolü
  bool isWdtReset = (resetMagic == WDT_MAGIC_VAL);
  
  Wire.begin();
  Wire.setWireTimeout(3000, true);

  bmp.begin(0x76);
  bmp.setSampling(Adafruit_BMP280::MODE_NORMAL,
                  Adafruit_BMP280::SAMPLING_X2,
                  Adafruit_BMP280::SAMPLING_X16,
                  Adafruit_BMP280::FILTER_X4,
                  Adafruit_BMP280::STANDBY_MS_125);
  mpu.begin();
  mpu.setAccelerometerRange(MPU6050_RANGE_4_G);
  mpu.setGyroRange(MPU6050_RANGE_500_DEG);
  mpu.setFilterBandwidth(MPU6050_BAND_21_HZ);
  
  SD.begin(PIN_SD_CS);
  
  openLog(isWdtReset);
  // Sadece yeni dosya açılmışsa başlıkları yaz. Eskiye ekliyorsak başlık yazıp veriyi bozma.
  if(logFile && !isWdtReset) writeHeader(); 

  float sA=0,sAx=0,sAy=0,sAz=0,sGx=0,sGy=0,sGz=0;
  sensors_event_t a,g,t;
  for(byte i=0;i<20;i++){
    sA+=bmp.readAltitude(1013.25);
    mpu.getEvent(&a,&g,&t);
    sAx+=a.acceleration.x/9.81;
    sAy+=a.acceleration.y/9.81;
    sAz+=a.acceleration.z/9.81;
    sGx+=g.gyro.x*57.2958;
    sGy+=g.gyro.y*57.2958;
    sGz+=g.gyro.z*57.2958;
    delay(50);
  }
  baseAlt=sA/20;
  axOff=sAx/20;ayOff=sAy/20;azOff=sAz/20;
  gxOff=sGx/20;gyOff=sGy/20;gzOff=sGz/20;

  bip(3);
  analogWrite(PIN_BUZZER,3);
  startMs=lastLog=millis();

  // Kurulum sorunsuz bitti, RAM'deki ölümsüz değişkene damgayı vuruyoruz.
  // Bir sonraki boot'ta güç kesilmemişse sistem bu damgayı tanıyıp eski dosyaya dönecek.
  resetMagic = WDT_MAGIC_VAL; 
  
  wdt_enable(WDTO_4S);
}

void loop(){
  wdt_reset();

  unsigned long now=millis();
  if(now-lastLog<LOG_INTERVAL_MS)return;
  lastLog=now;

  checkAndReopen();
  if(!logFile)return;

  float alt =bmp.readAltitude(1013.25);
  float temp=bmp.readTemperature();
  float pres=bmp.readPressure()/100.0;

  sensors_event_t a,g,t;
  mpu.getEvent(&a,&g,&t);

  float axr=a.acceleration.x/9.81;
  float ayr=a.acceleration.y/9.81;
  float azr=a.acceleration.z/9.81;

  float ax=axr-axOff;
  float ay=ayr-ayOff;
  float az=azr-azOff;
  float gx=(g.gyro.x*57.2958)-gxOff;
  float gy=(g.gyro.y*57.2958)-gyOff;
  float gz=(g.gyro.z*57.2958)-gzOff;

  float gf  =sqrt(ax*ax+ay*ay+az*az);
  float tilt=atan2(sqrt(axr*axr+ayr*ayr),abs(azr))*57.2958;

  logFile.print(now-startMs);logFile.print(',');
  logFile.print(alt,2);logFile.print(',');
  logFile.print(alt-baseAlt,2);logFile.print(',');
  logFile.print(temp,2);logFile.print(',');
  logFile.print(pres,2);logFile.print(',');
  logFile.print(ax,3);logFile.print(',');
  logFile.print(ay,3);logFile.print(',');
  logFile.print(az,3);logFile.print(',');
  logFile.print(gx,2);logFile.print(',');
  logFile.print(gy,2);logFile.print(',');
  logFile.print(gz,2);logFile.print(',');
  logFile.print(gf,3);logFile.print(',');
  logFile.println(tilt,2);

  logCount++;

  if (logCount % 10 == 0) {
     analogWrite(PIN_BUZZER, 20); 
     delay(2);
     analogWrite(PIN_BUZZER, 0);
  }

  if(logCount % 100 == 0){
    logFile.flush();
    if (logFile.getWriteError()) {
      logFile.clearWriteError();
      logFile.close();
      checkAndReopen();
    }
  }
}