/***************************************************************
*
*
* AM2321温湿度采集，采集的是数字信号
*
*
****************************************************************/
/*
#define sensor_add 0x03           //模块地址
#define sensor_fun 0x03          //命令功能：读传感器
#define  sensor_type 0x000A      //传感器类型：温湿度传感器
#define  sensor_length  0x0002   //传感器信息长度4个字节
#define  Send_Data_Length  0x0a  //发送的数据总长度
UINT8 Send_Data_Frame[10];       //数据帧
*/

#include "ioCC2530.h" 
#include "OnBoard.h"


unsigned char Am2321_Data[5]={0x00,0x00,0x00,0x00,0x00};//定义温湿度传感器数据存放区
UINT8 Sensor_Check;		  //校验和
UINT8 Sensor_AnswerFlag;  //收到起始标志位
UINT8 Sensor_ErrorFlag;   //读取传感器错误标志
uint  Sys_CNT;
/*******************************************************************/

#define Sensor_SDA P0_4     //定义P0.4为AM2321的数据口

#define SDADirOut P0DIR|=0x10;      //xxxx1M01
#define SDADirIn  P0DIR&=~0x10;

#define COM_R MDP0_4

/*******************************************************************/
UINT16 Get_AM2321_Data(void);
void Delay_1us(void);//声明普通延时函数
//void Delay_us(uint Time);
void Delay_us(void);

void Delay_10us(void);
void Delay_ms(uint Time);
unsigned char Read_SensorData(void);//声明读取AM2321数据函数
unsigned char Read_Sensor(void);//声明读取AM2321温湿度数据函数

/****************************
//延时函数
*****************************/
/*void Delay_1us(void) //1 us延时

{
    MicroWait(1);   
}

void Delay_us(uint Time) //us延时
{
  unsigned char i;
  for(i=0;i<Time;i++)
  {
     MicroWait(1);
  }
}

void Delay_ms(uint Time)//n ms延时
{
  unsigned char i;
  while(Time--)
  {
    for(i=0;i<100;i++)
     MicroWait(10);
  }
}*/

/****************************
        延时函数
*****************************/
void Delay_us(void) //1 us延时
{
  MicroWait(1);
   
}

void Delay_10us(void) //10 us延时
{
  Delay_us();
  Delay_us();
  Delay_us();
  Delay_us();
  Delay_us();
  Delay_us();
  Delay_us();
  Delay_us();
  Delay_us();
  Delay_us();   
  

 

  
}

void Delay_ms(uint Time)//n ms延时
{
  unsigned char i;
  while(Time--)
  {
    for(i=0;i<100;i++)
     Delay_10us();
  }
}




//**********************************************************************
//函数名：Read_SensorData(void)
//输入  ：无
//输出  ：单字节的温湿度数据或者校验值
//功能描述：读取单字节的AM2321的数据
//*************************************************************************
unsigned char Read_SensorData(void)
  {
	unsigned char i,cnt;
	unsigned char buffer,tmp;
	buffer = 0;
	for(i=0;i<8;i++)
	{
		cnt=0;
		while(!Sensor_SDA)	//检测上次低电平是否结束
		{
		  if(++cnt >= 290)
		   {
			  break;
		   }
		}
		//延时Min=26us Max50us 跳过数据"0" 的高电平
		Delay_10us();//这里虽然是延时10us的函数，但需结合前面运行的指令时间
                             //根据实际来确定调试时间，目的还是使得延时在Min=26us Max50us
                             //这样区分0和1.
            
                
		tmp =0;
		if(Sensor_SDA)//延时30us左右后如果数据口还是高，则该位为1，否则为0，见P19	 
		{
		  tmp = 1;
		}  
		cnt =0;
		while(Sensor_SDA)		//等待高电平 结束
		{
		   	if(++cnt >= 200)
			{
			  break;
			}
		}
		buffer <<=1; //移位，使得数据的最低位准备接收下一位
		buffer |= tmp;//把本次接收到的位加入到数据中	
	}
	return buffer;//返回单字节数据
  }

//**********************************************************************
//函数名：Read_Sensor(void)
//输入  ：无
//输出  ：无
//功能描述：读取AM2321的温湿度及校验值放在Sensor_Data[]中。
//*************************************************************************
unsigned char Read_Sensor(void)
  {
	unsigned char i;
        
        P0SEL &= 0xEF; //初始化P0.4口为通用I/O口
       
        SDADirOut; //设定P0.4口为输出
        Sensor_SDA = 0;//起始信号拉低，见AM2321数据手册P18
	Delay_ms(1);//拉低1ms左右，给AM2321发送起始信号
        
        Sensor_SDA = 1; //拉高，释放总线
        SDADirIn; //把P0.4设置为输入状态
	Delay_10us();//延时20us以上，即主机释放总线时间
        Delay_10us();
        
	if(Sensor_SDA == 0)//从高电平到低电平经过30us(大于20us)是否为低
	{               
           
	   //如果为低，那么传感器发出响应信号
	   Sensor_AnswerFlag = 1;//收到起始信号
	   Sys_CNT = 0;
           //判断从机是否发出 80us 的低电平响应信号是否结束	 
	   while((!Sensor_SDA))	//等待传感器响应信号80us的低电平结束
	   {
	     if(++Sys_CNT>300) //防止进入死循环
		 {
		   Sensor_ErrorFlag = 1;
		   return 0;
		  } 
	    }
	    Sys_CNT = 0;
	    //判断从机是否发出 80us 的高电平，如发出则进入数据接收状态
	    while((Sensor_SDA))//等待传感器响应信号80us的高电平结束
	    {
	       if(++Sys_CNT>300) //防止进入死循环
		   {
		     Sensor_ErrorFlag = 1;
		     return 0;
		   } 
	    } 		 
	    // 数据接收	传感器共发送40位数据 
	    // 即5个字节 高位先送  5个字节分别为湿度高位 湿度低位 温度高位 温度低位 校验和
	    // 校验和为：湿度高位+湿度低位+温度高位+温度低位
	    for(i=0;i<5;i++)
	    {
	      Am2321_Data[i] = Read_SensorData();
	    }
            if((Am2321_Data[0]+Am2321_Data[1]+Am2321_Data[2]+Am2321_Data[3])!=Am2321_Data[4])
	    {
               for(i=0;i<5;i++)
	       {
	          //Am2321_Data[i] = 0x02;
	       }
            }
	  }
	  else
	  {
	    Sensor_AnswerFlag = 0;	  // 未收到传感器响应	
            for(i=0;i<5;i++)
	    {
	      Am2321_Data[i] = 0x01;
	    }
	  }
	  return 1;
  }    
