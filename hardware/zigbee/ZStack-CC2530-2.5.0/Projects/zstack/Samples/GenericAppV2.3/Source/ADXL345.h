
#define HAL_TMP_CS_PORT 0
#define HAL_TMP_CS_PIN  4
#define HAL_TMP_SCK_PORT	0
#define HAL_TMP_SCK_PIN	5
#define HAL_TMP_MISO_PORT	0
#define HAL_TMP_MISO_PIN	2
#define HAL_TMP_MOSI_PORT	0
#define HAL_TMP_MOSI_PIN		3

#define HAL_IO_SET(port, pin, val)        HAL_IO_SET_PREP(port, pin, val)
#define HAL_IO_SET_PREP(port, pin, val)   st( P##port##_##pin## = val; )
#define HAL_IO_GET(port, pin)   HAL_IO_GET_PREP( port,pin)
#define HAL_IO_GET_PREP(port, pin)   ( P##port##_##pin)

#define ADI_CS_BEGIN() HAL_IO_SET(HAL_TMP_CS_PORT,HAL_TMP_CS_PIN,0)
#define ADI_CS_END() HAL_IO_SET(HAL_TMP_CS_PORT,HAL_TMP_CS_PIN,1)
#define ADI_SCK_0() 	HAL_IO_SET(HAL_TMP_SCK_PORT,HAL_TMP_SCK_PIN,0)
#define ADI_SCK_1() 	HAL_IO_SET(HAL_TMP_SCK_PORT,HAL_TMP_SCK_PIN,1)
#define ADI_MISO()	HAL_IO_GET(HAL_TMP_MISO_PORT,HAL_TMP_MISO_PIN)
#define ADI_DELAY()	{  asm("NOP");  asm("NOP"); asm("NOP"); asm("NOP");  }
#define ADI_DTA_0() 	HAL_IO_SET(HAL_TMP_MOSI_PORT,HAL_TMP_MOSI_PIN,0)
#define ADI_DTA_1() 	HAL_IO_SET(HAL_TMP_MOSI_PORT,HAL_TMP_MOSI_PIN,1)
#define ADI_MISO_INPUT() 	P0DIR&=~(1<<HAL_TMP_MISO_PIN)


//函数声明
void Delay(uint);
void EmptyChar(void);
void ACC_WriteByte(unsigned char cAddr,unsigned char cByte);
unsigned char ACC_ReadByte(unsigned char cAddr);
void UpdateXYZ(void);
void ACC_Init(void);

void hSensorInit(void);
void Get_ADXL345_Data(void);

unsigned char abs_c(signed char cc);
void delay_us(uint16 s);


static signed char cXval,cYval,cZval;
UINT8 pData[6];

void delay_us(uint16 s)
{
	uint16 i;
	for(i=0; i<s; i++);
	for(i=0; i<s; i++);
}
void ACC_WriteByte(unsigned char cAddr,unsigned char cByte)
{
	unsigned char i,j;
//	cAddr=cAddr;
	j=0x80;
	ADI_SCK_1();
	ADI_CS_BEGIN();
	ADI_DELAY();
	for(i=0;i<8;i++)
		{
		ADI_SCK_0();
		if(j&cAddr)
			{
			ADI_DTA_1();
			}
		else
			{
			ADI_DTA_0();
			}
		ADI_DELAY();
		ADI_SCK_1();
		ADI_DELAY();
		ADI_DELAY();
		j>>=1;
		}
	ADI_SCK_0();	
	j=0x80;
	for(i=0;i<8;i++)
		{
		ADI_SCK_0();
		if(j&cByte)
			{
			ADI_DTA_1();
			}
		else
			{
			ADI_DTA_0();
			}
		ADI_DELAY();
		ADI_SCK_1();
		ADI_DELAY();
		ADI_DELAY();
		j>>=1;
		}
//	ADI_SCK_0();	
	ADI_DELAY();
	ADI_SCK_1();	
	ADI_CS_END();
	ADI_SCK_1();	
	ADI_DELAY();
}
unsigned char ACC_ReadByte(unsigned char cAddr)
{
	unsigned char i,j;
	cAddr=cAddr|0x80;
	j=0x80;
	ADI_MISO_INPUT();
	ADI_SCK_1();
	ADI_CS_BEGIN();
	ADI_DELAY();
	for(i=0;i<8;i++)
		{
		ADI_SCK_0();
		if(j&cAddr)
			{
			ADI_DTA_1();
			}
		else
			{
			ADI_DTA_0();
			}
		ADI_DELAY();
		ADI_SCK_1();
		ADI_DELAY();
		ADI_DELAY();
		j>>=1;
		}
	ADI_SCK_0();	
	j=0x00;
	for(i=0;i<8;i++)
		{
		ADI_SCK_0();
		ADI_DELAY();
		ADI_SCK_1();
		ADI_DELAY();
		j<<=1;
		if(ADI_MISO())
			{
			j|=1;
			}
		}
//	ADI_SCK_0();	
	ADI_DELAY();
	ADI_SCK_1();	
	ADI_CS_END();
	ADI_SCK_1();	
	ADI_DELAY();
	return j;
}
void UpdateXYZ(void)
{
	//cXval=ACC_ReadByte(0x33);//(0x33);
	//cYval=ACC_ReadByte(0x35);
	//cZval=ACC_ReadByte(0x37);
        
        pData[0] = ACC_ReadByte(0x32);// 3
        pData[1] = ACC_ReadByte(0x33);// 4
        pData[2] = ACC_ReadByte(0x34);// 3
        pData[3] = ACC_ReadByte(0x35);// 4
        pData[4] = ACC_ReadByte(0x36);// 3
        pData[5] = ACC_ReadByte(0x37);
}
void ACC_Init(void)
{
	long i=0;
	ACC_WriteByte(0x01,0x52);
	while(i<100000L)
		{
		ADI_DELAY();
		i++;
		}
	/*ACC_WriteByte(0x1d,80);
	
	ACC_WriteByte(0x21,13);
	ACC_WriteByte(0x22,80);
	ACC_WriteByte(0x23,240);
	ACC_WriteByte(0x2A,0x07);

	ACC_WriteByte(0x31,0x04);//10bit,+-2G
	
	ACC_WriteByte(0x24,80);
	ACC_WriteByte(0x25,4);
	ACC_WriteByte(0x26,5);
	ACC_WriteByte(0x27,0x7F);

	ACC_WriteByte(0x2C,0x0A);
	ACC_WriteByte(0x2D,0x08);
	
	ACC_WriteByte(0x38,0);//0x40|31);

	ACC_WriteByte(0x2e,0x03);*/
        
        ACC_WriteByte(0x31,0x0B);
        ACC_WriteByte(0x2C,0x0F);
        ACC_WriteByte(0x2D,0x08);
        ACC_WriteByte(0x2e,0x80);
        ACC_WriteByte(0x1e,0x00);
        ACC_WriteByte(0x1F,0x00);
        ACC_WriteByte(0x20,0x05);
        
}
void hSensorInit(void)
{
		P0DIR|=(1<<HAL_TMP_SCK_PIN)|(1<<HAL_TMP_MOSI_PIN|(1<<HAL_TMP_CS_PIN));
		P0SEL&=~((1<<HAL_TMP_SCK_PIN)|(1<<HAL_TMP_MOSI_PIN)|(1<<HAL_TMP_MISO_PIN)|(1<<HAL_TMP_CS_PIN));
		ADI_CS_BEGIN();
		ADI_MISO_INPUT();
		ACC_Init();
}


/****************************************************************
主函数						
****************************************************************/

void Get_ADXL345_Data(void)
{	
  P0DIR = 0XFF;
  hSensorInit();

  delay_us(100);
  for(UINT8 i=0;i<100;i++)
  {
	UpdateXYZ();

    //Delay(5000); 
  
  }
}
