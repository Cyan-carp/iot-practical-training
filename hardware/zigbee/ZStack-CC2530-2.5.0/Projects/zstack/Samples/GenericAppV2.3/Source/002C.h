/***************************************************************
*
*
* 红外对射信号采集，开关信号量
*
*
****************************************************************/

//#include "ioCC2530.h"
//#include "initUART_Timer.h"


/**************************define*********************************/
//#define sensor_fun 0x03          //命令功能：读传感器
//#define  sensor_type 0x002C      //传感器类型：红外对射传感器

UINT16 Get_002C_Data(void);

/*********************************************************************  
*函数名：Get_Data
*功能描述：对AD进行初始化，并转换模拟信号为数字信号
*输入：无
*输出：AD转换后数字信号 8位无符号整形数
*********************************************************************/ 

UINT16 Get_002C_Data(void)
{
  unsigned char   i;
  UINT16  AdcValue;
  UINT16  value; 
  
  P0SEL |= 0x80; //初始化P0.7口为AD口
 
  
  AdcValue = 0;
  for( i = 0; i < 4; i++ )
  {
    ADC_SINGLE_CONVERSION(ADC_REF_VDD_V | ADC_14_BIT | ADC_AIN7_SENS);    // 使用3.3V参考电压，14位分辨率，AD源为：P0.7输入
    ADC_SAMPLE_SINGLE();                                                   //开启单通道ADC
    while(!ADC_SAMPLE_READY());                 //等待AD转换完成
    value =  ADCL >> 2;                         //ADCL寄存器低2位无效
    value |= (((UINT16)ADCH) << 6);    
    AdcValue += value;                          //AdcValue被赋值为4次AD值之和
  }
  value = AdcValue >> 2;                        //累加除以4，得到平均值
  return value>>3;                             //根据AD值，计算出实际的温度，精度1024
}



/*
UINT16 Get_002C_Data(void)
{
  UINT8   i;
  UINT16  AdcValue;
  UINT16  value1;
  UINT16  value; 

  AdcValue = 0;
  for( i = 0; i < 4; i++ )
  {
    ADC_SINGLE_CONVERSION(ADC_REF_VDD_V | ADC_14_BIT | ADC_AIN4_SENS);    // 使用3.3V参考电压，14位分辨率，AD源为：P07输入
    ADC_SAMPLE_SINGLE();                                                   //开启单通道ADC
    while(!ADC_SAMPLE_READY());                 //等待AD转换完成
    value =  ADCL >> 2;                         //ADCL寄存器低2位无效
    value |= (((UINT16)ADCH) << 6);    
    AdcValue += value;                          //AdcValue被赋值为4次AD值之和
  }
  value = AdcValue >> 2;                        //累加除以4，得到平均值
  value1 = value>>3;                             //根据AD值，计算出实际的温度
  if(value1>=0x01e0)
    rerurn 1;
  else  return 0;
}

*/
