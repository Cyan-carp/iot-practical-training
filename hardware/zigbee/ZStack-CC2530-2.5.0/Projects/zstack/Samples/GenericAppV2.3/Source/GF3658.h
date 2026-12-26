
#include "ioCC2530.h" 
#include "OnBoard.h"

#define COM1 P1_1

#define COM2 P1_0
#define COM3 P0_4
#define COM4 P0_1
#define COM5 P1_6

#define set1 P0_7
#define set2 P2_1
#define set3 P0_6

#define set4 P1_2
#define set5 P0_0
#define set6 P1_4
#define set7 P2_0
#define set8 P0_5


void GF3658_init(void);
void GF3658_data(unsigned char data1);

void GF3658_display(unsigned char data2);
void GF3658_map(unsigned char map);
void delay_GF(void);
void GF3658(void);
void delay_GF_Count(unsigned char b);


void GF3658_init(void)
{
       P0SEL &= 0x0C;
       P1SEL &= 0x80;
       P2SEL &= 0x80;
       
       //P0DIR |= 0x73;
       //P1DIR |= 0xFF;
       //P2DIR |= 0xff ;
       
       P0DIR |= 0xFF;
       P1DIR |= 0xFF;
       P2DIR |= 0xff ;
       
       
       
       //P0INP &= 0x00;
       //P1INP &= 0x00;
       //P2INP |= 0x40;

        COM1 = 0;
	COM2 = 0;
	COM3 = 0;
	COM4 = 0; 
	//COM5 = 0;

	set1 = 1;
	set2 = 1;
	set3 = 1;
	set4 = 1;
	set5 = 1;
	set6 = 1;
	set7 = 1;
	//set8 = 1;

}

void GF3658_data(unsigned char data1)
{
   	 unsigned char shi,ge;
	 data1 = (data1%100);
         shi  = (data1/10);
         COM1 = 1;
	 GF3658_display(shi);
	 delay_GF();
	 delay_GF_Count(10);
	 set1 = 1;
	 set2 = 1;
	 set3 = 1;
	 set4 = 1;
	 set5 = 1;
	 set6 = 1;
	 set7 = 1;
         COM1 = 0;
         //delay_GF();
         
	 ge   = data1%10;
	 COM2 = 1;
         
	 GF3658_display(ge);
	 delay_GF();
         delay_GF_Count(10);
	 set1 = 1;
	 set2 = 1;
	 set3 = 1;
	 set4 = 1;
	 set5 = 1;
	 set6 = 1;
	 set7 = 1;
         COM2 = 0;
         
	 //delay_GF();
}

void GF3658_display(unsigned char data2)
{
    switch(data2)
	{
	    case 0x00:
		                set1 = 0;
				set2 = 0;
				set3 = 0;
				set4 = 0;
				set5 = 0;
				set6 = 0;
			        set7 = 1;
                                set2 = 0;
				break;
	    case 0x01:
		        set1 = 1;
				set2 = 0;
				set3 = 0;
				set4 = 1;
				set5 = 1;
				set6 = 1;
				set7 = 1;
				break;
	    case 0x02:
		        set1 = 0;
				set2 = 0;
				set3 = 1;
				set4 = 0;
				set5 = 0;
				set6 = 1;
				set7 = 0;
				break;
	    case 0x03:
		        set1 = 0;
				set2 = 0;
				set3 = 0;
				set4 = 0;
				set5 = 1;
				set6 = 1;
			    set7 = 0;
				break;
	    case 0x04:
		        set1 = 1;
				set2 = 0;
				set3 = 0;
				set4 = 1;
				set5 = 1;
				set6 = 0;
				set7 = 0;
				break;
	    case 0x05:
		        set1 = 0;
				set2 = 1;
				set3 = 0;
				set4 = 0;
				set5 = 1;
				set6 = 0;
				set7 = 0;
				break;
	    case 0x06:
		        set1 = 0;
				set2 = 1;
				set3 = 0;
				set4 = 0;
				set5 = 0;
				set6 = 0;
				set7 = 0;
				break;
	    case 0x07:
		        set1 = 0;
				set2 = 0;
				set3 = 0;
				set4 = 1;
				set5 = 1;
				set6 = 1;
				set7 = 1;
				break;
	    case 0x08:
		        set1 = 0;
				set2 = 0;
				set3 = 0;
				set4 = 0;
				set5 = 0;
				set6 = 0;
				set7 = 0;
				break;
	    case 0x09:
		        set1 = 0;
				set2 = 0;
				set3 = 0;
				set4 = 1;
				set5 = 1;
				set6 = 0;
				set7 = 0;
				break;
		 
	}
}

void GF3658_map(unsigned char map)
{
  
    switch (map)
	{
	    case 0x01:
		           COM3 = 1;
			   set1 = 0;
			   delay_GF();
                           delay_GF_Count(10);
                           COM3 = 0;
			   set1 = 1;
			 
			   break;
		case 0x02:
		           COM3 = 1;
			   set2 = 0;
			   delay_GF();
                           delay_GF_Count(10);
                           COM3 = 0;
			   set2 = 1;
			 
			   break;
		case 0x03:
		           COM3 = 1;
			   set3 = 0;
			   delay_GF();
                           delay_GF_Count(10);
                           COM3 = 0;
			   set3 = 1;
                           
			
			   break;
		case 0x04:
		           COM3 = 1;
			   set4 = 0;
			   delay_GF();
                           delay_GF_Count(10);
                           COM3 = 0;
			   set4 = 1;
			 
			   break;
		case 0x05:
		           COM3 = 1;
			   set5 = 0;
			   delay_GF();
                           delay_GF_Count(10);
                           COM3 = 0;
			   set5 = 1;
			
			   break;
		case 0x08:
		           COM5 = 1;
			   set8 = 0;
			   delay_GF();
                           delay_GF_Count(10);
                           COM5 = 0;
			   set8 = 1;
			  
			   break;
		case 0x06:
		           COM3 = 1;
			   set6 = 0;
			   delay_GF();
                           delay_GF_Count(10);
                           COM3 = 0;
			   set6 = 1;
			  
			   break;
		case 0x07:
		           COM3 = 1;
			   set7 = 0;
			   delay_GF();
                           delay_GF_Count(10);
                           COM3 = 0;
			   set7 = 1;
			  
			   break;
		case 0x09:
		           COM4 = 1;
			   set1 = 0;
			   delay_GF();
                           delay_GF_Count(10);
                           COM4 = 0;
			   set1 = 1;
			  
			   break;
		case 0x0A:
		           COM4 = 1;
			   set2 = 0;
			   delay_GF();
                           delay_GF_Count(10);
                           COM4 = 0;
			   set2 = 1;
			  
			   break;
	    case 0x0B:
		           COM4 = 1;
			   set3 = 0;
			   delay_GF();
                           delay_GF_Count(10);
                           COM4 = 0;
			   set3 = 1;
			 
			   break;
		case 0x0C:
		           COM4 = 1;
			   set4 = 0;
			   delay_GF();
                           delay_GF_Count(10);
                           COM4 =0;
			   set4 = 1;
			  
			   break;
		 case 0x0D:
		           COM4 = 1;
			   set5 = 0;
			   delay_GF();
                           delay_GF_Count(10);
                           set5 = 1;
			   COM4 = 0;
			   break;
	     case 0x0E:
		           COM4 = 1;
			   set6 = 0;
			   delay_GF();
                           delay_GF_Count(10);
			   COM4 = 0;
			   set6 = 1;
			   break;
		       

	}
}

void GF3658(void)
{
        COM4 = 1;
	set1 = 0;
	delay_GF_Count(255);
	set2 = 0;
	delay_GF_Count(255);
	set3 = 0;
	delay_GF_Count(255);
	set4 = 0;
	delay_GF_Count(255);
	COM4 = 0;
	set1 = 1;
	set2 = 1;
	set3 = 1;
	set4 = 1;
}






void delay_GF(void)
{
    unsigned char a;
    for(a=150;a>0;a--);
  
}

void delay_GF_Count(unsigned char b)
{
    for(;b > 0; b--)
    {
         delay_GF();
         delay_GF();
    }
}


