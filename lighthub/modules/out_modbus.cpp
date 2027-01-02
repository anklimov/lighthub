#ifndef MBUS_DISABLE

#include "modules/out_modbus.h"
#include "Arduino.h"
#include "options.h"
#include "utils.h"
#include "Streaming.h"

#include "item.h"
#include <ModbusMaster.h>
#include "main.h"
#include <HardwareSerial.h>

extern aJsonObject *modbusObj;
extern ModbusMaster node;
extern short modbusBusy;
extern void modbusIdle(void) ;
uint32_t mbusSlenceTimer = 0;

// Stream directly to Serial/syslog. Keep the error and address ahead of
// variable-length names so long parameter names cannot hide the fault.
static const __FlashStringHelper *mbusError(uint8_t code)
{
    switch (code) {
        case ModbusMaster::ku8MBIllegalFunction:    return F("illegal function");
        case ModbusMaster::ku8MBIllegalDataAddress: return F("illegal address");
        case ModbusMaster::ku8MBIllegalDataValue:   return F("illegal value");
        case ModbusMaster::ku8MBSlaveDeviceFailure: return F("device failure");
        case 0x05: return F("acknowledge");
        case 0x06: return F("device busy");
        case 0x07: return F("negative ack");
        case 0x08: return F("parity error");
        case 0x0A: return F("no gateway path");
        case 0x0B: return F("target timeout");
        case ModbusMaster::ku8MBInvalidSlaveID:    return F("wrong slave ID");
        case ModbusMaster::ku8MBInvalidFunction:   return F("wrong function");
        case ModbusMaster::ku8MBResponseTimedOut:  return F("timeout");
        case ModbusMaster::ku8MBInvalidCRC:        return F("bad CRC");
        default: return F("unknown error");
    }
}

static Print &mbusTarget(Print &out, Item *item, const char *param)
{
    if (item && item->itemArr && item->itemArr->name) out << item->itemArr->name;
    else out << '?';
    if (param) out << '/' << param;
    return out;
}

static Print &mbusLog(Print &out, Item *item, const char *param = nullptr)
{
    out << F("MBUS: ");
    return mbusTarget(out, item, param) << ' ';
}

static Print &logTransaction(Item *item, const char *param, bool write, uint8_t result,
                             int regType, uint16_t reg, int count)
{
    Print &out = result ? errorSerial : debugSerial;
    out << (write ? F("MBUS: write ") : F("MBUS: read "));
    if (result) {
        out << F("0x");
        if (result < 16) out << '0';
        out << _HEX(result) << ' ' << mbusError(result);
    } else out << F("OK");
    out << F(" id:") << item->getArg(0);
    switch (regType) {
        case MODBUS_HOLDING_REG_TYPE:  out << F(" reg:"); break;
        case MODBUS_INPUT_REG_TYPE:    out << F(" ir:"); break;
        case MODBUS_COIL_REG_TYPE:     out << F(" coil:"); break;
        case MODBUS_DISCRETE_REG_TYPE: out << F(" din:"); break;
        default: out << F(" type:") << regType << F(" addr:");
    }
    out << reg;
    if (count != 1) out << '-' << uint16_t(reg + count - 1);
    out << ' ';
    return mbusTarget(out, item, param);
}

struct reg_t
{
  const char verb[4];
  const uint8_t id;
};

/*
struct serial_t
{
  const char verb[4];
  const serialParamType mode;
};
*/

#define PAR_I16 1
#define PAR_I32 2
#define PAR_U16 3
#define PAR_U32 4
#define PAR_I8H 5
#define PAR_I8L 6
#define PAR_U8H 7
#define PAR_U8L 8
#define PAR_TENS 9
#define PAR_100 10
#define PAR_COIL 11


const reg_t regSize_P[] PROGMEM =
{
  { "i16", (uint8_t) PAR_I16 },
  { "i32", (uint8_t) PAR_I32 },
  { "u16", (uint8_t) PAR_U16 },
  { "u32", (uint8_t) PAR_U32 },
  { "i8h", (uint8_t) PAR_I8H },
  { "i8l", (uint8_t) PAR_I8L },
  { "u8h", (uint8_t) PAR_U8H },
  { "u8l", (uint8_t) PAR_U8L },
  { "x10", (uint8_t) PAR_TENS },
  { "100", (uint8_t) PAR_100 }
 // { "bit", (uint8_t) PAR_COIL }
} ;
#define regSizeNum sizeof(regSize_P)/sizeof(reg_t)

/**
 * @brief Меняет порядок байтов в 16-битном числе.
 * @param x Входное число.
 * @return Число с изменённым порядком байтов.
 */
uint16_t swap (uint16_t x) {return  ((x & 0xff) << 8) | ((x & 0xff00) >> 8);}

/**
 * @brief Преобразует строку в тип регистра.
 * @param str Строка с типом регистра.
 * @return Код типа регистра.
 */
int  str2regSize(char * str)
{
  for(uint8_t i=0; i<regSizeNum && str;i++)
      if (strcmp_P(str, regSize_P[i].verb) == 0)
           return pgm_read_byte_near(&regSize_P[i].id);
  return (int) PAR_I16;
}

//TODO irs etc
/**
 * @brief Получает имя параметра по номеру регистра.
 * @param parameters JSON-объект с параметрами.
 * @param regnum Номер регистра.
 * @return Имя параметра или NULL.
 */
char * getParamNameByReg(aJsonObject * parameters, long regnum)
{
  if (!parameters) return NULL;

  aJsonObject * i = parameters->child;
  while (i)
  {
  aJsonObject *  regObj = aJson.getObjectItem(i, "reg");
  if (regObj && regObj->type == aJson_Int && regObj->valueint == regnum) 
      {
        debugSerial << F("MBUS: ") << i->name << F(" reg:") << uint16_t(regnum) << endl;
        return i->name;
      }
  i=i->next;
  }
return NULL;  
}

/**
 * @brief Проверяет наличие действия в JSON-объекте.
 * @param execObj JSON-объект.
 * @return true, если действие найдено, иначе false.
 */
bool haveAction(aJsonObject * execObj)
{
aJsonObject * j = execObj->child;  
switch (execObj->type) 
{
case aJson_Object:
      while (j)
        {
          if (j->name && *j->name && (*j->name != '@')) return true;
          j=j->next;
        }
      break;
case aJson_Array:
      while (j)
        {
          if (haveAction(j)) return true;
          j=j->next;
        }
}        
return false;
}

/**
 * @brief Загружает и применяет конфигурацию Modbus.
 * @return true, если конфигурация успешно загружена, иначе false.
 */
bool out_Modbus::getConfig()
{
  // Retrieve and store template values from global modbus settings
  if (!store || !item || !item->itemArg || (item->itemArg->type != aJson_Array) || aJson.getArraySize(item->itemArg)<2 || !modbusObj)
  {
    mbusLog(errorSerial, item) << (!modbusObj ? F("missing modbus config") : F("invalid item config")) << endl;
    return false;
  }
  aJsonObject * templateIdObj = aJson.getArrayItem(item->itemArg, 1);
  if (templateIdObj->type != aJson_String || !templateIdObj->valuestring)
            {
              mbusLog(errorSerial, item) << F("invalid template") << endl;
              return false;
            }
  aJsonObject * templateObj = aJson.getObjectItem(modbusObj, templateIdObj->valuestring);
  if (!templateObj || templateObj->type != aJson_Object)
            {
              mbusLog(errorSerial, item) << F("template not found: ") << templateIdObj->valuestring << endl;
              return false;
            }

  store->parameters = aJson.getObjectItem(templateObj, "par");
  if (!store->parameters || store->parameters->type != aJson_Object) {
      mbusLog(errorSerial, item) << F("invalid par") << endl;
      return false;
  }
  aJsonObject * serialParamObj=aJson.getObjectItem(templateObj, "serial");
  if (serialParamObj && serialParamObj->type == aJson_String) store->serialParam = str2SerialParam(serialParamObj->valuestring);
     else store->serialParam = SERIAL_8N1;

  aJsonObject * baudObj=aJson.getObjectItem(templateObj, "baud");
  if (baudObj && baudObj->type == aJson_Int && baudObj->valueint > 0) store->baud = baudObj->valueint;
     else store->baud = 9600;

    #if defined (__SAM3X8E__)
    modbusSerial.begin(store->baud, static_cast <USARTClass::USARTModes> (store->serialParam));
    #elif defined (ARDUINO_ARCH_ESP8266)
    modbusSerial.begin(store->baud, static_cast <SerialConfig>(store->serialParam));
    #elif defined (ARDUINO_ARCH_ESP32)
    modbusSerial.begin(store->baud, (store->serialParam),MODBUS_UART_RX_PIN,MODBUS_UART_TX_PIN);
    #else
    modbusSerial.begin(store->baud, (store->serialParam));
    #endif

  aJsonObject * pollObj=aJson.getObjectItem(templateObj, "poll");
  if (pollObj && pollObj->type == aJson_Object)
    {
      store->pollingRegisters=aJson.getObjectItem(pollObj, "regs");
      store->pollingIrs=aJson.getObjectItem(pollObj, "irs");
      store->pollingCoils=aJson.getObjectItem(pollObj, "coils");
      store->poolingDiscreteIns=aJson.getObjectItem(pollObj, "dins");
      aJsonObject * delayObj= aJson.getObjectItem(pollObj, "delay");
      if (delayObj) store->pollingInterval = delayObj->valueint;
          else store->pollingInterval = 1000;

    }
  else {
    store->pollingRegisters = store->pollingIrs = nullptr;
    store->pollingCoils = store->poolingDiscreteIns = nullptr;
    store->pollingInterval = 1000;
  }

  // initializing @S where needed
  // Creating for parameters where prefetch required  
  mbusLog(debugSerial, item) << F("prefetch regs") << endl;
  aJsonObject * i = store->parameters->child;
  while (i)
  {
  if (i->type != aJson_Object) return false;
  aJsonObject *  prefetchObj = aJson.getObjectItem(i, "prefetch");
  if (prefetchObj && prefetchObj->type == aJson_Boolean && prefetchObj->valuebool) 
      {
        createLastMeasured(i->name);
      }
  i=i->next;
  }

  mbusLog(debugSerial, item) << F("referenced regs") << endl;
  i = store->parameters->child;
  // Creating for parameters used in references from another parameters
  while (i)
  {
  aJsonObject *  mapObj = aJson.getObjectItem(i, "map");
  if (mapObj && mapObj->type == aJson_Object)
      {
        aJsonObject *  defObj = aJson.getObjectItem(mapObj, "def");
        if (defObj && defObj->type == aJson_Int)
          {
            createLastMeasured(getParamNameByReg(store->parameters,defObj->valueint));
          }

  if (defObj && defObj->type == aJson_String)
          {
            createLastMeasured(defObj->valuestring);
          }        
  }
  i=i->next;
  }
  mbusLog(debugSerial, item) << F("regs with actions") << endl;
  // Check - if  action configured for object and create
  aJsonObject * itemParametersObj = aJson.getArrayItem(item->itemArg, 2);
  if (itemParametersObj)
  {
    i = itemParametersObj->child;
    while (i)
    { 
      if (haveAction(i)) createLastMeasured(i);
      i=i->next;     
    }
  }

  return true;
  //store->addr=item->getArg(0);
  }


/**
 * @brief Создаёт поле для хранения последнего измеренного значения по имени параметра.
 * @param name Имя параметра.
 * @return true, если успешно, иначе false.
 */
int  out_Modbus::createLastMeasured(char * name)
{
if (!name) return false;  
aJsonObject * itemParametersObj = aJson.getArrayItem(item->itemArg, 2);
return createLastMeasured(aJson.getObjectItem(itemParametersObj,name));          
}

/**
 * @brief Создаёт поле для хранения последнего измеренного значения по JSON-объекту.
 * @param execObj JSON-объект параметра.
 * @return true, если успешно, иначе false.
 */
int  out_Modbus::createLastMeasured(aJsonObject * execObj)
{
  if (!execObj) return false; 
        
  aJsonObject * markObj = execObj;
    if (execObj->type == aJson_Array) 
      {
      markObj = execObj->child;  
      //storeLastValue = true;
      }
  if (!markObj) return false;

  aJsonObject *lastMeasured = aJson.getObjectItem(markObj,"@S");
  if (lastMeasured) return false;

  mbusLog(debugSerial, item, execObj->name) << F("add @S") << endl;
  aJson.addNumberToObject(markObj, "@S", (long) 0);

  lastMeasured = aJson.getObjectItem(markObj,"@S");
  if (!lastMeasured) return false;
  lastMeasured->subtype |= LM_VALUE_EMPTY;
  return true;        
}

/**
 * @brief Получает объект последнего измеренного значения по имени параметра.
 * @param name Имя параметра.
 * @return JSON-объект или NULL.
 */
aJsonObject * out_Modbus::getLastMeasured(char * name)
{
if (!name) return NULL;  
aJsonObject * itemParametersObj = aJson.getArrayItem(item->itemArg, 2);
return getLastMeasured (aJson.getObjectItem(itemParametersObj,name));
}

/**
 * @brief Получает объект последнего измеренного значения по JSON-объекту.
 * @param execObj JSON-объект параметра.
 * @return JSON-объект или NULL.
 */
aJsonObject * out_Modbus::getLastMeasured(aJsonObject * execObj)
{
if (!execObj) return NULL;  
if (execObj->type == aJson_Array) execObj = execObj->child; 
aJsonObject *lastMeasured = aJson.getObjectItem(execObj,"@S");
if (lastMeasured && lastMeasured->type == aJson_Int) return lastMeasured;
return NULL;
}

void out_Modbus::setLastMeasured(aJsonObject * lastMeasured, int32_t val)
{
 //aJsonObject *lastMeasured = getLastMeasured (execObj);
 if (lastMeasured)
      {
        lastMeasured->valueint = val;
        //lastMeasured->subtype&=~LM_VALUE_OUTDATED;
        //lastMeasured->subtype&=~LM_VALUE_EMPTY;
        lastMeasured->subtype = 0;

      }

}

/**
 * @brief Инициализирует канал Modbus и загружает конфигурацию.
 * @return 1 при успехе, 0 при ошибке.
 */
int  out_Modbus::Setup()
{
abstractOut::Setup();    
if (!store) store= (mbPersistent *)item->setPersistent(new mbPersistent());
if (!store)
              { mbusLog(errorSerial, item) << F("out of memory") << endl;
                return 0;}

store->timestamp=millisNZ();
if (getConfig())
    {
        mbusLog(infoSerial, item) << F("config loaded id:") << item->getArg(0) << endl;
        setStatus(CST_INITIALIZED);
        return 1;
      }
else
 {
    setStatus(CST_FAILED);
    Stop();
    return 0;
  }

}

/**
 * @brief Останавливает работу канала Modbus и освобождает ресурсы.
 * @return 1 при успехе.
 */
int  out_Modbus::Stop()
{
mbusLog(debugSerial, item) << F("de-init") << endl;

if (store) delete store;
item->setPersistent(NULL);
store = NULL;
return 1;
}




/**
 * @brief Читает данные из Modbus-устройства.
 * @param reg Номер регистра.
 * @param regType Тип регистра.
 * @param count Количество регистров.
 * @param param Имя параметра для диагностики prefetch и вложенного чтения.
 * @return true, если чтение успешно, иначе false.
 */
bool out_Modbus::readModbus(uint16_t reg, int regType, int count, const char *param)
{
uint8_t result;
switch (regType) {
    case MODBUS_HOLDING_REG_TYPE:
        result = node.readHoldingRegisters(reg, count);
        break;
    case MODBUS_COIL_REG_TYPE:
        result = node.readCoils(reg, count);
        break;
    case MODBUS_DISCRETE_REG_TYPE:
        result = node.readDiscreteInputs(reg, count);
        break;
    case MODBUS_INPUT_REG_TYPE:
        result = node.readInputRegisters(reg, count);
        break;
    default:
        mbusLog(errorSerial, item, param) << F("unsupported type:") << regType << F(" addr:") << reg << endl;
        return false;
 }
mbusSlenceTimer = millisNZ(); 
if (result != node.ku8MBSuccess)
    logTransaction(item, param, false, result, regType, reg, count) << endl;
// This ModbusMaster fork reports the last word index for FC03/04.
else if ((regType == MODBUS_HOLDING_REG_TYPE || regType == MODBUS_INPUT_REG_TYPE)
         && node.available() < count - 1) {
    mbusLog(errorSerial, item, param) << F("short read reg:") << reg << endl;
    return false;
}
return (result == node.ku8MBSuccess);
}



/**
 * @brief Находит и обрабатывает регистр Modbus, выполняет сопоставление и действия.
 * @param registerNum Номер регистра.
 * @param posInBuffer Позиция в буфере ответа.
 * @param regType Тип регистра.
 * @param registerFrom Начальный регистр диапазона.
 * @param registerTo Конечный регистр диапазона.
 * @param doExecution Выполнять ли действие.
 * @param submitParam Флаг для подавления повторных действий.
 * @param depth Число уже выполненных переходов по ссылкам `map.def` (максимум 3).
 * @return Команда itemCmd с результатом.
 */
itemCmd out_Modbus::findRegister(uint16_t registerNum, uint16_t posInBuffer, uint8_t regType, uint16_t registerFrom, uint16_t registerTo, bool doExecution, bool *submitParam, uint8_t depth)
{
    if (!store || !store->parameters) return itemCmd();
  aJsonObject * paramObj = store->parameters->child;
  
  bool tmpSubmitParam;  
  if (!submitParam) submitParam=&tmpSubmitParam;  
  *submitParam=true;

  //bool is8bit = false;
  while (paramObj)
          { 
            int8_t       parType = PAR_I16;
            aJsonObject *regObj=NULL;
            switch (regType) {
              case MODBUS_HOLDING_REG_TYPE: 
                regObj = aJson.getObjectItem(paramObj, "reg");
                break;
              case MODBUS_INPUT_REG_TYPE:  
                regObj = aJson.getObjectItem(paramObj, "ir");
                break;
              case MODBUS_COIL_REG_TYPE:  
                regObj = aJson.getObjectItem(paramObj, "coil");  
                parType = PAR_COIL;
                break;
              case MODBUS_DISCRETE_REG_TYPE:  
                regObj = aJson.getObjectItem(paramObj, "din");  
                parType = PAR_COIL;  
            }  

              if (regObj && regObj->type == aJson_Int && regObj->valueint == registerNum)
                    {
                    aJsonObject *idObj = aJson.getObjectItem(paramObj, "id");                 
                    aJsonObject * itemParametersObj = aJson.getArrayItem(item->itemArg, 2);
                    const bool bits = parType == PAR_COIL;
                    uint16_t data = node.getResponseBuffer(bits ? posInBuffer / 16 : posInBuffer);
                    bool executeWithoutCheck=false; //Afler recurrent check, all dublicatess and suppressing checked by recurrent 
                    bool submitRecurrentOut = false; //false if recurrent check find duplicates 
                    char buf[16];

                    int32_t param = 0; // @S and @V are signed 32-bit JSON integers
                    itemCmd   mappedParam;
                    aJsonObject *typeObj = aJson.getObjectItem(paramObj, "type");
                    aJsonObject *mapObj = aJson.getObjectItem(paramObj, "map");

                    if (typeObj && typeObj->type == aJson_String) parType=str2regSize(typeObj->valuestring);
                    switch(parType) {

                      case PAR_I16:
                      param = int16_t(data);
                      mappedParam.Int(param);
                      break;

                      case PAR_U16:
                      param=data;
                      mappedParam.Int((uint32_t)data);
                      break;

                      case PAR_I32:
                      case PAR_U32:
                      if (registerNum >= registerTo || bits) {
                          mbusLog(errorSerial, item, paramObj->name) << F("missing word reg:") << registerNum << endl;
                          return itemCmd();
                      }
                      param = int32_t(swap(data) | (uint32_t(swap(node.getResponseBuffer(posInBuffer+1))) << 16));
                      if (parType == PAR_I32) mappedParam.Int(param);
                      else mappedParam.uInt(uint32_t(param));
                      break;

                      case PAR_I8H:
                      case PAR_I8L:
                      param = int8_t(parType == PAR_I8H ? data >> 8 : data);
                      mappedParam.Int(param);
                      break;

                      case PAR_U8L:
                      //is8bit=true;
                      param = data & 0xFF;
                      mappedParam.Int((uint32_t)param);
                      break;

                      case PAR_U8H:
                      //is8bit=true;
                      param = (data & 0xFF00) >> 8;
                      mappedParam.Int((uint32_t)param);
                      break;

                      case PAR_TENS:
                      param=int16_t(data);
                      mappedParam.Tens((int16_t) data);
                      break;

                      case PAR_100:
                      param=int16_t(data);
                      mappedParam.Tens_raw((int16_t) data * (TENS_BASE/100));
                      mappedParam.Float((int32_t) (int16_t) data/100.);
                      break;

                      case PAR_COIL:
                      param = (data >> (posInBuffer % 16)) & 1;
                      mappedParam.Int((uint32_t)param);
                    }
                       
                    traceSerial << F("MBUS: ") << paramObj->name << F(" addr:") << registerNum
                                << F(" type:") << int(parType) << F(" val:") << mappedParam.toString(buf,sizeof(buf)) << endl;

                  if (mapObj && (mapObj->type==aJson_Array || mapObj->type==aJson_Object))
                    {
                       mappedParam=mappedParam.doReverseMapping(mapObj);
                       if (!mappedParam.isCommand() && !mappedParam.isValue())  //Not mapped
                          {  
                          aJsonObject *defMappingObj;
                          defMappingObj = mapObj->type == aJson_Object ? aJson.getObjectItem(mapObj, "def") : nullptr;
                          if (defMappingObj)
                             {
                              switch (defMappingObj->type)
                               {
                                case aJson_Int: //register/coil/.. number
                                  // Bound stack use even for indirect cycles across poll ranges.
                                  if (depth >= 3 || defMappingObj->valueint == registerNum ||
                                      uint32_t(defMappingObj->valueint) > UINT16_MAX) {
                                      mbusLog(errorSerial, item, paramObj->name) << F("invalid map.def") << endl;
                                      return itemCmd();
                                  }
                                  traceSerial << F("MBUS: lookup addr:") << uint16_t(defMappingObj->valueint) << endl;
                                  if ((defMappingObj->valueint>= registerFrom) && (defMappingObj->valueint<=registerTo))  
                                      {   
                                      mappedParam = findRegister(defMappingObj->valueint,defMappingObj->valueint-registerFrom,regType,registerFrom,registerTo,false,&submitRecurrentOut,depth+1);
                                      executeWithoutCheck=true;
                                      traceSerial << F("MBUS: nested submit:") << submitRecurrentOut << endl;
                                      }
                                  else 
                                  {
                                  mbusLog(debugSerial, item, paramObj->name) << F("fetch def addr:") << uint16_t(defMappingObj->valueint) << endl;
                                  ////to prevent CORRUPTION if using same buffer
                                  uint16_t localBuffer = 0;
                                  node.setResponseBuffer(&localBuffer,1);
                                  if (readModbus(defMappingObj->valueint,regType,1,paramObj->name))
                                    {
                                      mappedParam = findRegister(defMappingObj->valueint,0,regType,defMappingObj->valueint,defMappingObj->valueint,false,&submitRecurrentOut,depth+1);
                                      executeWithoutCheck=true;
                                    }
                                  node.setDefaultResponseBuffer();
                                  }
                                  if (executeWithoutCheck && !mappedParam.isCommand() && !mappedParam.isValue())
                                      return itemCmd();
                                break;
                                case aJson_String: // parameter name
                                 traceSerial << F("MBUS: lookup ") << defMappingObj->valuestring << endl;
                                 if (itemParametersObj && itemParametersObj->type ==aJson_Object) 
                                    {      
                                      //Searching item param for nested mapping 
                                      //Retrive previous data
                                            aJsonObject *lastMeasured = getLastMeasured(defMappingObj->valuestring); 
                                            if (lastMeasured) 
                                            {
                                            traceSerial << F("MBUS: last:") << lastMeasured->valueint << endl;
                                            //Searching template param for nested mapping
                                            aJsonObject * templateParObj = aJson.getObjectItem(store->parameters,defMappingObj->valuestring);
                                              if (templateParObj)
                                                 {
                                                  int8_t nestedParType = PAR_I16;
                                                  
                                                  aJsonObject * nestedTypeObj = aJson.getObjectItem(templateParObj, "type");
                                                  if (nestedTypeObj && nestedTypeObj->type == aJson_String) parType=str2regSize(nestedTypeObj->valuestring);

                                                  switch(nestedParType) {
                                                      case PAR_I16:
                                                      case PAR_I32:
                                                      mappedParam.Int((int32_t)lastMeasured->valueint);
                                                      break;

                                                      case PAR_U32:
                                                      case PAR_U16:
                                                      case PAR_U8L:
                                                      case PAR_U8H:
                                                      case PAR_COIL:
                                                      mappedParam.Int((uint32_t)lastMeasured->valueint);
                                                      break;

                                                      case PAR_TENS:
                                                      mappedParam.Tens((int16_t) data);
                                                      break;

                                                      case PAR_100:
                                                      mappedParam.Tens_raw((int16_t) lastMeasured->valueint * (TENS_BASE/100));
                                                      mappedParam.Float((int32_t) (int16_t) lastMeasured->valueint/100.);
                                                      break;
                                                      default: mbusLog(errorSerial, item, templateParObj->name) << F("invalid type:") << int(nestedParType) << endl;
                                                    }

                                                  aJsonObject * nestedMapObj = aJson.getObjectItem(templateParObj, "map");  
                                                  if (nestedMapObj && (nestedMapObj->type==aJson_Array || nestedMapObj->type==aJson_Object)) mappedParam=mappedParam.doReverseMapping(nestedMapObj);
                                                  traceSerial << F("MBUS: nested map:") << mappedParam.toString(buf,sizeof(buf)) << endl;

                                                  if (!(lastMeasured->subtype & LM_VALUE_OUTDATED))
                                                      {
                                                          executeWithoutCheck=true;
                                                          submitRecurrentOut=true;
                                                          lastMeasured->subtype|= LM_VALUE_OUTDATED;
                                                      }

                                                 } 
                                            } //nested have lastMeasured
                                    }
                                break;
                               }
                             }                          
             }  
                        else   
                           traceSerial << F("MBUS: map:") << mappedParam.toString(buf,sizeof(buf)) << endl;
                    } //mapping       

                    if (doExecution && idObj && idObj->type==aJson_Int) 
                       switch (idObj->valueint)
                        {
                          case S_CMD: 
                          mappedParam.saveItem(item,FLAG_COMMAND);
                            break;
                          case S_SET:
                          mappedParam.saveItem(item,FLAG_PARAMETERS);
                        }

                
                    if (itemParametersObj && itemParametersObj->type ==aJson_Object)
                          {
                          aJsonObject *execObj = aJson.getObjectItem(itemParametersObj,paramObj->name);
                          if (execObj) 
                                      {
                                   //   if (!doExecution || haveAction(execObj)) //if no action in execObj - do not save last value to avoid confuse further recurrent check
                                   //   {   
                                                    //Retrive previous data
                                                    aJsonObject *lastMeasured = getLastMeasured(execObj); 
                                                    if (lastMeasured)
                                                    { 
                                                                if (lastMeasured->valueint == param && !(lastMeasured->subtype & LM_VALUE_EMPTY))
                                                                      {
                                                                        //if recurrent call but value was readed before
                                                                       if (!doExecution && !(lastMeasured->subtype & LM_VALUE_OUTDATED)) 
                                                                                    {
                                                                                    *submitParam=true; //never used
                                                                                    lastMeasured->subtype|=LM_VALUE_OUTDATED;
                                                                                    return mappedParam;
                                                                                    }
                                                                        *submitParam=false; //supress repeating execution for same val
                                                                      }
                                                                else  
                                                                      {
                                                                      traceSerial << F("MBUS: ") << paramObj->name << F(" @S:") << param << endl;
                                                                      setLastMeasured(lastMeasured,param);
                                                                      }
                                                    }            
                                  //    }

                                       if (executeWithoutCheck)
                                            {
                                            
                                            if (doExecution && (submitRecurrentOut || *submitParam)) 
                                                  {
                                                  //debugSerial<<F("MBUS: exec ");mappedParam.debugOut();  
                                                  executeCommand(execObj, -1, mappedParam); 
                                                  *submitParam=true; //if requrrent check has submit smth - report it.  
                                                  }
                                                
                                            return mappedParam;  
                                            }

                                      if (*submitParam && doExecution)                                       
                                      {   
                                      // Compare with last submitted val (if @V NOT marked as NULL in config)
                                       aJsonObject * markObj = execObj;
                                       if (execObj->type == aJson_Array) 
                                            {
                                            markObj = execObj->child;  
                                            //storeLastValue = true;
                                            }
                                       aJsonObject *settedValue = aJson.getObjectItem(markObj,"@V");                      
                                       if (settedValue && settedValue->type==aJson_Int && settedValue->valueint == param)
                                          {    
                                           traceSerial << F("MBUS: skip: same as target") << endl;
                                           *submitParam=false;
                                          }  
                                        else 
                                          {
                                          if (doExecution) 
                                                    {
                                                    //debugSerial<<F("MBUS: exec ");mappedParam.debugOut();    
                                                    executeCommand(execObj, -1, mappedParam);
                                                    }
                                          // if param updated by device and no new value queued to send - update @V to avoid "Ignored - equal with setted val" 
                                          if (settedValue && !(execObj->subtype & MB_NEED_SEND)) 
                                              settedValue->valueint=param;
                                          }
                                      } //to be executed
                                      } //ExecObj
                          } //item Parameters
                     
                    return mappedParam;
                    } //reg == regNum
            paramObj=paramObj->next;
          } //while
return itemCmd();
}


/**
 * @brief Опрос Modbus-устройства по списку регистров.
 * @param reg JSON-объект с регистрами.
 * @param regType Тип регистра.
 */
void out_Modbus::pollModbus(aJsonObject * reg, int regType)
{
    if (!reg || reg->type != aJson_Array) return;
    // ModbusMaster has 64 response words, with 16 coil/discrete bits per word.
    const uint16_t limit = (regType == MODBUS_COIL_REG_TYPE || regType == MODBUS_DISCRETE_REG_TYPE) ? 1024 : 64;
    for (reg = reg->child; reg; reg = reg->next) {
        aJsonObject *first = reg, *last = reg;
        if (reg->type == aJson_Array && aJson.getArraySize(reg) == 2) {
            first = reg->child;
            last = first->next;
        }
        if (first->type != aJson_Int || last->type != aJson_Int ||
            first->valueint < 0 || last->valueint > UINT16_MAX ||
            last->valueint < first->valueint || last->valueint - first->valueint >= limit) {
            mbusLog(errorSerial, item) << F("invalid poll range") << endl;
            continue;
        }
        const uint16_t from = first->valueint, to = last->valueint;
        const uint16_t count = to - from + 1;
        if (readModbus(from, regType, count)) {
            for (uint16_t pos = 0; pos < count; ++pos)
                findRegister(from + pos, pos, regType, from, to);
        }
    }
}

/**
 * @brief Инициализирует линию связи Modbus.
 */
void out_Modbus::initLine()
{
//store->serialParam=(USARTClass::USARTModes) SERIAL_8N1;
    #if defined (__SAM3X8E__)
    modbusSerial.begin(store->baud, static_cast <USARTClass::USARTModes> (store->serialParam));
    #elif defined (ARDUINO_ARCH_ESP8266)
    modbusSerial.begin(store->baud, static_cast <SerialConfig>(store->serialParam));
    #elif defined (ESP32)
    //modbusSerial.begin(store->baud, store->serialParam);
    //delay(100);
    modbusSerial.updateBaudRate (store->baud); //Some terrible error in ESP32 core with uart reinit
    #else
    modbusSerial.begin(store->baud, (store->serialParam));
    #endif
    //debugSerial<< store->baud << F("---")<< store->serialParam<<endl;
    node.begin(item->getArg(0), modbusSerial);
}

/**
 * @brief Отправляет значение в Modbus-устройство.
 * @param paramName Имя параметра.
 * @param outValue JSON-объект с отправляемым значением.
 * @param attempt Номер попытки для журнала.
 * @return 1 при успехе, 0 при ошибке обмена, отрицательное значение при отмене или ошибке конфигурации.
 */
int out_Modbus::sendModbus(char * paramName, aJsonObject * outValue, uint8_t attempt)
{
 if (!store) {mbusLog(errorSerial, item, paramName) << F("no storage") << endl; return -1;}

 aJsonObject * templateParamObj = aJson.getObjectItem(store->parameters, paramName);
 if (!templateParamObj) {mbusLog(errorSerial, item, paramName) << F("no template") << endl; return -1;}

 aJsonObject * regObj = aJson.getObjectItem(templateParamObj, "reg");

 if (!regObj)
    {  
    regObj = aJson.getObjectItem(templateParamObj, "coil");
    if (!regObj) {mbusLog(errorSerial, item, paramName) << F("no reg/coil") << endl; return -2;}
       else outValue->subtype = PAR_COIL;
    } 
 if (regObj->type != aJson_Int || uint32_t(regObj->valueint) > UINT16_MAX ||
     (regObj->valueint == UINT16_MAX && (outValue->subtype == PAR_I32 || outValue->subtype == PAR_U32))) {
     mbusLog(errorSerial, item, paramName) << F("invalid reg/coil") << endl;
     return -2;
 }

 aJsonObject * prefetchObj = aJson.getObjectItem(templateParamObj, "prefetch");
 aJsonObject *lastMeasured =  NULL;

 int res = -1;

if (prefetchObj && (prefetchObj->type == aJson_Boolean) && prefetchObj->valuebool) 
                                      {
                                                      int modbusRegType =  (outValue->subtype == PAR_COIL) ? MODBUS_COIL_REG_TYPE:MODBUS_HOLDING_REG_TYPE;
                                                      mbusLog(debugSerial, item, paramName) << F("prefetch addr:") << uint16_t(regObj->valueint) << endl;

                                                      /// to prevent CORRUPTIOIN if using same buffer
                                                      uint16_t localBuffer = 0;
                                                      node.setResponseBuffer(&localBuffer,1);

                                                      bool successRead = readModbus(regObj->valueint,modbusRegType,1,paramName);
                                                      mbusSlenceTimer = millisNZ();   
                                                      

                                                      if (successRead)
                                                        {
                                                          #ifdef PREFETCH_EXEC_IMMEDIALELLY
                                                          // option to execute if changed immediatelly
                                                          bool submited = false;
                                                          findRegister(regObj->valueint,0,modbusRegType,regObj->valueint,regObj->valueint,true,&submited);
                                                          node.setDefaultResponseBuffer();

                                                          if (submited)
                                                                {
                                                                  mbusLog(debugSerial, item, paramName) << F("changed, write cancelled") << endl;
                                                                  return -3;
                                                                }
                                                           else   mbusLog(debugSerial, item, paramName) << F("unchanged, writing") << endl;
                                                           
                                                          
                                                          #else
                                                          // Option to skip writing if change, let next polling take of change           
                                                          aJsonObject * itemParametersObj = aJson.getArrayItem(item->itemArg, 2);
                                                          if (itemParametersObj && itemParametersObj->type ==aJson_Object)
                                                                                    {
                                                                                    aJsonObject *execObj = aJson.getObjectItem(itemParametersObj,paramName);
                                                                                    if (execObj) 
                                                                                                {
                                                                                                //aJsonObject * markObj = execObj;
                                                                                                //if (execObj->type == aJson_Array) markObj = execObj->child;  
                                                                                                //Retrive previous data
                                                                                                lastMeasured = getLastMeasured(execObj);// aJson.getObjectItem(markObj,"@S");
                                                                                                if (lastMeasured)
                                                                                                { 
                                                                                                          //if   (lastMeasured->type == aJson_Int)
                                                                                                           // {
                                                                                                            traceSerial << F("MBUS: last:") << lastMeasured->valueint << F(" now:") << localBuffer << endl;

                                                                                                            const uint8_t type = outValue->subtype;
                                                                                                            const int32_t current = type == PAR_I16 || type == PAR_TENS || type == PAR_100
                                                                                                                ? int32_t(int16_t(localBuffer)) : int32_t(localBuffer);
                                                                                                            if (lastMeasured->valueint != current)
                                                                                                                  {
                                                                                                                    mbusLog(debugSerial, item, paramName) << F("changed, write cancelled") << endl;
                                                                                                                    node.setDefaultResponseBuffer();
                                                                                                                    return -3;
                                                                                                                  }
                                                                                                            else  
                                                                                                                  {
                                                                                                                  if (outValue->valueint == current)
                                                                                                                  {
                                                                                                                    mbusLog(debugSerial, item, paramName) << F("already at target:") << localBuffer << endl;
                                                                                                                    node.setDefaultResponseBuffer();
                                                                                                                    return -4;
                                                                                                                  }

                                                                                                                  mbusLog(debugSerial, item, paramName) << F("unchanged, writing") << endl;
                                                                                                                  }
                                                                                                            //}
                                                                                                }            
                                                                                                }
                                                                                    }
                                                        #endif  
                                                       }
                                                       node.setDefaultResponseBuffer();
                                                      

                                      }


                    // modbusIdle() can update the queued value while waiting for a reply.
                    const auto requested = outValue->valueint;
                    const uint8_t type = outValue->subtype;
                    uint8_t secondResult = 0;
                    switch(outValue->subtype) {
                      case PAR_U16:
                      case PAR_I16:  
                      case PAR_TENS:
                      case PAR_100:
                      res = node.writeSingleRegister(regObj->valueint,outValue->valueint);
                      break;
            
                      break;
                      case PAR_I32:
                      case PAR_U32:
                      res = node.writeSingleRegister(regObj->valueint,swap(outValue->valueint & 0xFFFF));
                      secondResult = node.writeSingleRegister(regObj->valueint+1,swap(outValue->valueint >> 16));
                      res += secondResult;
                      break;

                      case PAR_U8L:
                      case PAR_I8L:
                      res = node.writeSingleRegister(regObj->valueint,outValue->valueint & 0xFF);                 
                      break;

                      case PAR_U8H:
                      case PAR_I8H:
                      res = node.writeSingleRegister(regObj->valueint,(outValue->valueint & 0xFFFF)>> 8);
                      break;
                      case PAR_COIL:
                      res = node.writeSingleCoil (regObj->valueint,outValue->valueint);
                      break;
                    }
 mbusSlenceTimer = millisNZ();                   
 // Keep the original aggregate for retry/state logic, never decode its sum
 // as an exception. Log only after both writes and the silence timestamp.
 if (res < 0) {
     mbusLog(errorSerial, item, paramName) << F("unsupported write type:") << type << endl;
 } else {
     const int kind = type == PAR_COIL ? MODBUS_COIL_REG_TYPE : MODBUS_HOLDING_REG_TYPE;
     const uint16_t reg = regObj->valueint;
     if (!res) {
         const int count = (type == PAR_I32 || type == PAR_U32) ? 2 : 1;
         logTransaction(item, paramName, true, 0, kind, reg, count) << F(" val:") << requested << endl;
     } else {
         auto logFailure = [&](uint16_t address, uint8_t code) {
             logTransaction(item, paramName, true, code, kind, address, 1)
                 << F(" val:") << requested << F(" try:") << attempt << endl;
         };
         if (res != secondResult) logFailure(reg, res - secondResult);
         if (secondResult) logFailure(reg + 1, secondResult);
     }
 }

//If wrote - suppress action on poll 
if ((res ==0) && (outValue->type == aJson_Int) && lastMeasured && (lastMeasured->type == aJson_Int)) setLastMeasured(lastMeasured,outValue->valueint);


 return ( res == 0);
}

/**
 * @brief Осуществляет опрос и отправку команд Modbus.
 * @param cause Причина вызова (например, медленный опрос).
 * @return Интервал следующего опроса.
 */
int out_Modbus::Poll(short cause)
{
if (cause==POLLING_SLOW) return 0;  
bool lineInitialized = false;  

if (!store || !store->parameters || modbusBusy || (Status() != CST_INITIALIZED) || (mbusSlenceTimer && !isTimeOver(mbusSlenceTimer,millis(),200))) return 0;

aJsonObject * itemParametersObj = aJson.getArrayItem(item->itemArg, 2);
if (itemParametersObj && itemParametersObj->type ==aJson_Object)
           {
            aJsonObject *execObj = itemParametersObj->child; 
            bool onceSendOk=false;
            while (execObj && ((execObj->type == aJson_Object) || (execObj->type == aJson_Array)) && !onceSendOk)
                          {     
                             
                                 if ((execObj->subtype & MB_NEED_SEND) && !(execObj->subtype & MB_SEND_ERROR))
                                 {

                                aJsonObject * markObj = execObj;
                                if (execObj->type == aJson_Array) markObj = execObj->child; 

                                 aJsonObject *outValue = aJson.getObjectItem(markObj,"@V");                      
                                      if (outValue)
                                          {    
                                                modbusBusy=1;
                                                if (!lineInitialized)
                                                    {
                                                      lineInitialized=true;  
                                                      initLine();
                                                    }

                                              int sendRes;
                                              int32_t savedValue;
                                              bool needResend;
                                              do
                                                  {
                                                  savedValue = outValue->valueint;  
                                                  sendRes = sendModbus(execObj->name,outValue,(execObj->subtype & 3) + 1);
                                                  needResend = (savedValue != outValue->valueint);
                                                  while(needResend && mbusSlenceTimer && !isTimeOver(mbusSlenceTimer,millis(),200)) modbusIdle();
                                                  }
                                              while (needResend); //repeat sending if target value changed while we're waited for mbus responce

                                              switch (sendRes) 
                                              {
                                               case 1: //success
                                               case -4: //equal tatget
                                                 //execObj->subtype&=~ MB_NEED_SEND;
                                                 execObj->subtype = 0;
                                                 onceSendOk=true;
                                                 ///return 1; //relax
                                                 break;
                                               case 0: //fault 
                                                 execObj->subtype |= MB_SEND_ERROR;  
                                                 if ((execObj->subtype & 3) != MB_SEND_ATTEMPTS) execObj->subtype++;
                                                 break;
                                               case -3:
                                                 //outValue->valueint=
                                                 //execObj->subtype&=~ MB_NEED_SEND; 
                                                 execObj->subtype = 0;
                                                 break;                                              
                                               default: //param not found
                                                 execObj->subtype&=~ MB_NEED_SEND;
                                               }    
                                          }
                                  }   
                            execObj=execObj->next;          
                           }
           modbusBusy=0;                
           }
  

if (isTimeOver(store->timestamp,millis(),store->pollingInterval) && ( !mbusSlenceTimer || isTimeOver(mbusSlenceTimer,millis(),200)))
{

// Clean_up FLAG_SEND_ERROR flag 
if (itemParametersObj && itemParametersObj->type ==aJson_Object)
           {
            aJsonObject *execObj = itemParametersObj->child; 
            while (execObj && ((execObj->type == aJson_Object) || (execObj->type == aJson_Array)))
                          {     
                                 if (execObj->subtype & MB_SEND_ERROR) execObj->subtype&=~ MB_SEND_ERROR;
                                 if ((execObj->subtype & 0x3) >= MB_SEND_ATTEMPTS) 
                                                                        {
                                                                        //execObj->subtype&=~ MB_NEED_SEND;
                                                                        //Clean ERROR, NEED, Attempts
                                                                        mbusLog(errorSerial, item, execObj->name) << F("write failed after ") << MB_SEND_ATTEMPTS << F(" attempts") << endl;
                                                                        execObj->subtype = 0;
                                                                        }

                                 execObj=execObj->next;
                          }     
           }                

// if some polling configured
if (store->pollingRegisters || store->pollingIrs || store->pollingCoils || store->poolingDiscreteIns)
  {
    traceSerial << F("MBUS: poll ") << item->itemArr->name << endl;
    modbusBusy=1;

    if (!lineInitialized)
    {
    lineInitialized=true;  
    initLine();
    }

    pollModbus(store->pollingRegisters,MODBUS_HOLDING_REG_TYPE);
    pollModbus(store->pollingIrs,MODBUS_INPUT_REG_TYPE);
    pollModbus(store->pollingCoils,MODBUS_COIL_REG_TYPE);  
    pollModbus(store->poolingDiscreteIns ,MODBUS_DISCRETE_REG_TYPE);  
    traceSerial << F("MBUS: end poll ") << item->itemArr->name << endl;

  //Non blocking waiting to release line
  uint32_t time = millis();
  while (!isTimeOver(time,millis(),50))
             modbusIdle();

  modbusBusy =0;
  }
 store->timestamp=millisNZ();  
}

return store->pollingInterval;
};

/**
 * @brief Возвращает тип канала.
 * @return CH_MBUS.
 */
int out_Modbus::getChanType()
{
   return CH_MBUS;
}

/**
 * @brief Отправляет команду itemCmd в Modbus по шаблону параметра.
 * @param templateParamObj JSON-объект шаблона параметра.
 * @param cmd Команда itemCmd.
 * @return 1 при успехе, 0 при ошибке.
 */
int out_Modbus::sendItemCmd(aJsonObject *templateParamObj, itemCmd cmd)
{
if (templateParamObj)
{
int suffixCode = cmd.getSuffix(); 
//bool isCommand = cmd.isCommand();
if (!suffixCode) return 0;

char *suffixStr =templateParamObj->name;   
// We have find template for suffix or suffixCode
itemCmd  cmdValue =  itemCmd(ST_VOID,CMD_VOID);
long Value = 0;
int8_t    regType = PAR_I16;
aJsonObject * typeObj = aJson.getObjectItem(templateParamObj, "type");
aJsonObject * mapObj = aJson.getObjectItem(templateParamObj, "map");
aJsonObject * sendchangesObj = aJson.getObjectItem(templateParamObj, "sendchanges");


                    if (typeObj && typeObj->type == aJson_String) regType=str2regSize(typeObj->valuestring);
                    switch(regType) {
                      case PAR_I16:
                      case PAR_U16:
                      case PAR_I32:
                      case PAR_U32:
                      case PAR_U8L:
                      case PAR_U8H: 
                      case PAR_I8H:
                      case PAR_I8L:
                     
                        cmdValue=cmd.doMapping(mapObj);
                        if (!cmdValue.isValue())return 0;
                        Value=cmdValue.getInt();
                      break;
                      case PAR_TENS:
                        cmdValue=cmd.doMapping(mapObj);
                        if (!cmdValue.isValue())return 0;
                        Value=cmdValue.getTens();
                      break;  
                      case PAR_100:  
                        cmdValue=cmd.doMapping(mapObj);
                        if (!cmdValue.isValue())return 0;
                        Value=cmdValue.getTens_raw()*(100/TENS_BASE);
                    }

traceSerial << F("MBUS: ") << item->itemArr->name << '/' << suffixStr << F(" val:") << Value << endl;
aJsonObject * itemParametersObj = aJson.getArrayItem(item->itemArg, 2);
if (itemParametersObj && itemParametersObj->type ==aJson_Object)
           {
            aJsonObject *execObj =  aJson.getObjectItem(itemParametersObj,suffixStr); 
            if (execObj && ((execObj->type == aJson_Object) || (execObj->type == aJson_Array)))
                          {   

                                      
                                      aJsonObject * markObj = execObj;
                                      if (execObj->type == aJson_Array) markObj = execObj->child;
                                       aJsonObject *outValue = aJson.getObjectItem(markObj,"@V");  
                                       aJsonObject *lastMeasured = getLastMeasured(markObj);
                                       //Todo - check if already good value
                                       if (outValue && sendchangesObj && sendchangesObj->type == aJson_Boolean && sendchangesObj->valuebool)
                                       {
                                        if (lastMeasured)
                                           {
                                           if (lastMeasured->valueint == Value &&  !(lastMeasured->subtype))
                                            {
                                              mbusLog(debugSerial, item, execObj->name) << F("skip: same as read") << endl;
                                              return 1; 
                                            }
                                           }
                                        else if ((outValue->valueint == Value) && (outValue->subtype == (regType & 0xF)))
                                            {
                                              mbusLog(debugSerial, item, execObj->name) << F("skip: same as sent") << endl;
                                              return 1;
                                            }

                                       }


                                       //Schedule update
                                        execObj->subtype |= MB_NEED_SEND;

                                                            
                                        if (outValue) // Existant. Preserve original @type
                                            {    
                                            outValue->valueint=Value;
                                            outValue->subtype =regType & 0xF; 
                                            }
                                        else //No container to store value yet 
                                        // If no  @V in config - creating with INT type - normal behavior - no supress in-to-out 
                                            {
                                              mbusLog(debugSerial, item, execObj->name) << F("add @V") << endl;
                                              aJson.addNumberToObject(markObj, "@V", Value);
                                              outValue = aJson.getObjectItem(markObj,"@V");  
                                              if (outValue) outValue->subtype =regType & 0xF; 
                                            }
/* Conflict with pre-fetching
                                        aJsonObject *polledValue = aJson.getObjectItem(markObj,"@S"); 
                                        if (polledValue && outValue->type == aJson_Int) 
                                                                {
                                                                traceSerial<<"MBUS: not Stored "<<Value<<" to @S of "<<item->itemArr->name<<":"<<templateParamObj->name<<endl;  
                                                                polledValue->valueint=Value; //to pevent suppressing to change back to previously polled value if this occurs before next polling
                                                                polledValue->subtype&=~MB_VALUE_OUTDATED;
                                                                }
     */                                                           

                                                
                           }  
           }
return 1;  
}
else return 0;
}

//!Control unified Modbus item  
// Priority of selection sub-items control to:
// 1. if defined standard suffix Code inside cmd
// 2. custom textual subItem
// 3. non-standard numeric  suffix Code equal param id

/**
 * @brief Унифицированное управление Modbus-каналом.
 * @param cmd Команда itemCmd.
 * @param subItem Имя подэлемента.
 * @param toExecute Выполнять ли команду.
 * @param authorized Авторизовано ли выполнение.
 * @return Результат выполнения.
 */
int out_Modbus::Ctrl(itemCmd cmd,   char* subItem, bool toExecute,bool authorized)
{
if (!store) return -1;

int          suffixCode = cmd.getSuffix();
aJsonObject *templateParamObj = NULL;
int          res = -1;

// trying to find parameter in template with name == subItem (NB!! standard suffixes dint working here)
if (subItem && strlen (subItem) && store && store->parameters) 
      
      {
      templateParamObj = aJson.getObjectItem(store->parameters, subItem);
      res= sendItemCmd(templateParamObj,cmd);
      }
else

// No subitem, trying to find suffix with root item  - (Trying to find template parameter where id == suffixCode)
      {
      if (store && store->parameters) templateParamObj = store->parameters->child;
      bool suffixFinded = false;
        while (templateParamObj)
                {
                  aJsonObject *idObj = aJson.getObjectItem(templateParamObj, "id");
                  if (idObj && idObj->type==aJson_Int && idObj->valueint == suffixCode) 
                                  {
                                    res= sendItemCmd(templateParamObj,cmd);
                                    suffixFinded = true;
                                  }
                  templateParamObj=templateParamObj->next;                       
                }
         if (!suffixFinded) mbusLog(errorSerial, item) << F("no template for suffix:") << suffixCode << endl;
      } 
return res;          
}


#endif
