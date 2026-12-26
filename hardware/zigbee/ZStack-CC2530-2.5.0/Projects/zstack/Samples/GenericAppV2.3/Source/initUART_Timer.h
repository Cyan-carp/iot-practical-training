//By QIUJIE TECH. LTD.
//http://shop61716900.taobao.com/

#include <ioCC2530.h>
#define uint unsigned int
#define RLED   P1_0	        //定义LED1为P10口控制
#define GLED   P1_1	        //定义LED2为P11口控制
#define YLED   P1_4	        //定义LED3为P14口控制
// Data
typedef unsigned char       BYTE;

// Unsigned numbers
typedef unsigned char       UINT8;
typedef unsigned char       INT8U;
//typedef unsigned short      UINT16;
typedef unsigned short      INT16U;
typedef unsigned long       UINT32;
typedef unsigned long       INT32U;

// Signed numbers
typedef signed char         INT8;
//typedef signed short        INT16;
typedef signed long         INT32;

void InitClock(void);
void InitUART0(void);
void sendUART(UINT8 temp[],UINT8 length);
void Delay(uint n);

#define ADC_REF_1_25_V      0x00
#define ADC_REF_VDD_V      0x80

#define ADC_14_BIT          0x30
#define ADC_TEMP_SENS       0x0E
#define ADC_AIN7_SENS       0x07
#define ADC_AIN4_SENS       0x04


#define DISABLE_ALL_INTERRUPTS() (IEN0 = IEN1 = IEN2 = 0x00)

#define ADC_SINGLE_CONVERSION(settings) \
   do{ ADCCON3 = (settings); }while(0)

#define ADC_SAMPLE_SINGLE() \
  do { ADC_STOP(); ADCCON1 |= 0x40;  } while (0)

#define ADC_SAMPLE_READY()  (ADCCON1 & 0x80)

#define ADC_STOP() \
  do { ADCCON1 |= 0x30; } while (0)

#define ADC14_TO_CELSIUS(ADC_VALUE) ( ((ADC_VALUE) >> 4) - 335)

/**************************
系统时钟 不分频
计数时钟 32分频
**************************/
void InitClock(void)
{
    CLKCONCMD = 0x28;           //时器计数时钟设定为1M Hz,  系统时钟设定为32 MHz 
    while(CLKCONSTA & 0x40);    //等晶振稳定
}


void sendUART(UINT8 temp[],UINT8 length)
{
  for(UINT8 count = 0;count<length;count++)
  {
    U0DBUF = temp[count];
    while(UTX0IF == 0);     //等待发送结束
    UTX0IF = 0;
  }
}



/****************************************************************
  延时函数				
****************************************************************/
void Delay(uint n)
{
	uint i;
	for(i=0;i<n;i++);
	for(i=0;i<n;i++);
	for(i=0;i<n;i++);
	for(i=0;i<n;i++);
	for(i=0;i<n;i++);
}

