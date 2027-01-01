#ifndef PWM_DISABLE
#include "modules/out_pwm.h"
#include "Arduino.h"
#include "options.h"
#include "Streaming.h"

#include "item.h"
#include "main.h"
#include "dmx.h"

namespace {
#if defined(ARDUINO_ARCH_ESP32) && ESP_ARDUINO_VERSION_MAJOR < 3
// Core 2.x analogWrite never reclaims a channel when the pin is detached.
// Track only active channels, not every possible GPIO. Zero means free.
#ifdef SOC_LEDC_SUPPORT_HS_MODE
uint8_t ledcPins[SOC_LEDC_CHANNEL_NUM * 2];
#else
uint8_t ledcPins[SOC_LEDC_CHANNEL_NUM];
#endif

bool writePwm(uint8_t pin, uint8_t duty)
{
    int channel = -1;
    for (unsigned i = 0; i < sizeof(ledcPins); ++i) {
        if (ledcPins[i] == pin + 1) {
            ledcWrite(i, duty);
            return true;
        }
        if (!ledcPins[i]) channel = i;
    }
    if (channel < 0 || !ledcSetup(channel, 1000, 8)) {
        errorSerial << F("PWM: no LEDC channel for pin ") << pin << endl;
        return false;
    }
    ledcPins[channel] = pin + 1;
    ledcAttachPin(pin, channel);
    ledcWrite(channel, duty);
    return true;
}
#else
bool writePwm(short pin, uint8_t duty)
{
    analogWrite(pin, duty);
    return true;
}
#endif

bool validPwmPin(short pin)
{
#if defined(ARDUINO_ARCH_ESP32)
    return pin >= 0 && pin < SOC_GPIO_PIN_COUNT && digitalPinCanOutput(pin);
#elif defined(NUM_DIGITAL_PINS)
    return unsigned(pin) < NUM_DIGITAL_PINS;
#else
    return pin >= 0;
#endif
}
}

int  out_pwm::Setup()
{
if (!item || !iaddr) return 0;
abstractOut::Setup();    
debugSerial<<F("PWM-Out #")<<iaddr<<F(" ")<<item->itemArr->name<<F(" init")<<endl;
const short pins = numArgs == 3 || numArgs == 4 ? numArgs : 1;
for (short i = 0; i < pins; ++i)
    if (!validPwmPin(getChannelAddr(i))) return 0;
for (short i = 0; i < pins; ++i) {
    const short pin = getChannelAddr(i);
    if (!isProtectedPin(pin)) pinMode(pin, OUTPUT);
}
 //timer 0 for pin 13 and 4
 //timer 1 for pin 12 and 11
 //timer 2 for pin 10 and 9
 //timer 3 for pin 5 and 3 and 2
 //timer 4 for pin 8 and 7 and 6
 //prescaler = 1 ---> PWM frequency is 31000 Hz
 //prescaler = 2 ---> PWM frequency is 4000 Hz
 //prescaler = 3 ---> PWM frequency is 490 Hz (default value)
 //prescaler = 4 ---> PWM frequency is 120 Hz
 //prescaler = 5 ---> PWM frequency is 30 Hz
 //prescaler = 6 ---> PWM frequency is <20 Hz
#if defined(__AVR_ATmega2560__)
 int tval = 7;             // this is 111 in binary and is used as an eraser
 TCCR4B &= ~tval;   // this operation (AND plus NOT),  set the three bits in TCCR2B to 0
 TCCR3B &= ~tval;
 tval = 2;
 TCCR4B |= tval;
 TCCR3B |= tval;
#endif

setStatus(CST_INITIALIZED);
return 1;
}

int  out_pwm::Stop()
{
if (!item || !iaddr) return 0;
debugSerial<<F("PWM-Out #")<<iaddr<<F(" ")<<item->itemArr->name<<F(" stop")<<endl;
const short pins = numArgs == 3 || numArgs == 4 ? numArgs : 1;
for (short i = 0; i < pins; ++i) {
    const short pin = getChannelAddr(i);
    if (!validPwmPin(pin)) continue;
#if defined(ARDUINO_ARCH_ESP32)
#if ESP_ARDUINO_VERSION_MAJOR >= 3
    ledcDetach(pin);
#else
    for (uint8_t &owner : ledcPins) {
        if (owner == pin + 1) {
            ledcDetachPin(pin);
            owner = 0;
            break;
        }
    }
#endif
#endif
    if (!isProtectedPin(pin)) pinMode(pin, INPUT);
}
setStatus(CST_UNKNOWN);
return 1;
}


int out_pwm::getChanType()
{
  if (item)
  {
  //debugSerial<<F("PWM Chan type ");  
  switch (numArgs)
  {
    case 3:
  //  debugSerial<<F("RGB")<<endl;
      return CH_RGB;

    case 4:
  //  debugSerial<<F("RGBW")<<endl;
      return CH_RGBW;

    case 5:
   // debugSerial<<F("RGBWW")<<endl;
      return CH_RGBWW;

    default:
   // debugSerial<<F("#")<<item->itemType<<endl;
      return item->itemType;
  }
 }
  return 0;
}

int out_pwm::PixelCtrl(itemCmd cmd, char* subItem, bool show, bool authorized)
{
if (!item || !iaddr || !show || Status() != CST_INITIALIZED) return 0;

bool   inverse  = (item->getArg()<0);
short  cType    = getChanType();
uint8_t storageType;

/*
switch (cmd.getCmd()){
  case CMD_OFF:
    cmd.Percents(0);
  break;
}
*/

 switch (cType)
  {
    case CH_PWM:
          { short k ;
            if (authorized || !isProtectedPin(iaddr))
                      {
                      k = cmd.getPercents255(inverse);
                      if (k < 0 || !writePwm(iaddr, k)) return 0;
                      debugSerial<<F("Pin:")<<iaddr<<F("=")<<k<<endl;
                      }
                else  errorSerial<<F("Pin:")<<iaddr<<F(" protected")<<endl;     
            return 1;
          }
    case CH_RGB:
     storageType=ST_RGB;
     break;
    case CH_RGBW:
     storageType=ST_RGBW;
     break;
    default:
     storageType=ST_PERCENTS255;
   }

itemCmd st(storageType,CMD_VOID);

st.assignFrom(cmd);

auto output = [&](short pin, uint8_t value) {
    return (!authorized && isProtectedPin(pin)) || writePwm(pin, value);
};
if (cType == CH_RGBW && !output(getChannelAddr(3), st.param.w)) return 0;
if (cType != CH_RGB && cType != CH_RGBW) return 0;
return output(iaddr, st.param.r) && output(getChannelAddr(1), st.param.g) &&
       output(getChannelAddr(2), st.param.b);
}
#endif
