/******************************************************************************
  Filename:       GenericApp.c
  Revised:        $Date: 2010-12-21 10:27:34 -0800 (Tue, 21 Dec 2010) $
  Revision:       $Revision: 24670 $

  Description:    Generic Application (no Profile).


  Copyright 2004-2010 Texas Instruments Incorporated. All rights reserved.

  IMPORTANT: Your use of this Software is limited to those specific rights
  granted under the terms of a software license agreement between the user
  who downloaded the software, his/her employer (which must be your employer)
  and Texas Instruments Incorporated (the "License").  You may not use this
  Software unless you agree to abide by the terms of the License. The License
  limits your use, and you acknowledge, that the Software may not be modified,
  copied or distributed unless embedded on a Texas Instruments microcontroller
  or used solely and exclusively in conjunction with a Texas Instruments radio
  frequency transceiver, which is integrated into your product. Other than for
  the foregoing purpose, you may not use, reproduce, copy, prepare derivative
  works of, modify, distribute, perform, display or sell this Software and/or
  its documentation for any purpose.

  YOU FURTHER ACKNOWLEDGE AND AGREE THAT THE SOFTWARE AND DOCUMENTATION ARE
  PROVIDED 揂S IS?WITHOUT WARRANTY OF ANY KIND, EITHER EXPRESS OR IMPLIED,
  INCLUDING WITHOUT LIMITATION, ANY WARRANTY OF MERCHANTABILITY, TITLE,
  NON-INFRINGEMENT AND FITNESS FOR A PARTICULAR PURPOSE. IN NO EVENT SHALL
  TEXAS INSTRUMENTS OR ITS LICENSORS BE LIABLE OR OBLIGATED UNDER CONTRACT,
  NEGLIGENCE, STRICT LIABILITY, CONTRIBUTION, BREACH OF WARRANTY, OR OTHER
  LEGAL EQUITABLE THEORY ANY DIRECT OR INDIRECT DAMAGES OR EXPENSES
  INCLUDING BUT NOT LIMITED TO ANY INCIDENTAL, SPECIAL, INDIRECT, PUNITIVE
  OR CONSEQUENTIAL DAMAGES, LOST PROFITS OR LOST DATA, COST OF PROCUREMENT
  OF SUBSTITUTE GOODS, TECHNOLOGY, SERVICES, OR ANY CLAIMS BY THIRD PARTIES
  (INCLUDING BUT NOT LIMITED TO ANY DEFENSE THEREOF), OR OTHER SIMILAR COSTS.

  Should you have any questions regarding your right to use this Software,
  contact Texas Instruments Incorporated at www.TI.com.
******************************************************************************/

/*********************************************************************
  This application isn't intended to do anything useful, it is
  intended to be a simple example of an application's structure.

  This application sends "Hello World" to another "Generic"
  application every 15 seconds.  The application will also
  receive "Hello World" packets.

  The "Hello World" messages are sent/received as MSG type message.

  This applications doesn't have a profile, so it handles everything
  directly - itself.

  Key control:
    SW1:
    SW2:  initiates end device binding
    SW3:
    SW4:  initiates a match description request
*********************************************************************/

/*********************************************************************
 * INCLUDES
 */
#include "OSAL.h"
#include "AF.h"
#include "ZDApp.h"
#include "ZDObject.h"
#include "ZDProfile.h"

#include "Enddevice.h"
#include "DebugTrace.h"

#if !defined( WIN32 )
  #include "OnBoard.h"
#endif

/* HAL */
#include "hal_lcd.h"
#include "hal_led.h"
#include "hal_key.h"
#include "hal_uart.h"

#include "ioCC2530.h"
#include "initUART_Timer.h"
//********************传感器包含头文件********************************
#include "002E.h"
#include "002C.h"
#include "AM2321.h"
//#include "ADXL345.h"             //3D加速度传感器
//#include "GF3658.h"
//*********************************************************************

#define UINT8 unsigned char

UINT8 MbusBuffer[128];
//unsigned char buffer[128];
unsigned char buffer[128];




UINT8 Crc_buf[2];
UINT8 Testbuf[3]={0x01,0x01,0x01};







unsigned char devid;
unsigned char flag_A = 0;
unsigned char flag_1 = 0;
unsigned char flag_2 = 0;
unsigned char flag_5 = 0;
unsigned char flag_6 = 0;
unsigned char peng = 1;
unsigned char status = 1;
unsigned char flag_A1 = 40;
unsigned char Bujin_data = 0;
unsigned char bufferx,buffery,bufferz;


unsigned char buffer_91[15] = {0x01,0x10,0x00,0x48,0x00,0x01,0x02,0x00,0x01,0x68,0x18};
unsigned char buffer_92[15] = {0x01,0x10,0x00,0x48,0x00,0x01,0x02,0x00,0x02,0x28,0x19};

unsigned char buffer_61[7] = {0x06,0x03,0x02,0x01,0x01,0xcd,0xd4};
unsigned char buffer_62[7] = {0x06,0x03,0x02,0x01,0x00,0x0c,0x14};

UINT16 temp;
UINT16 hydata;
extern unsigned char Am2321_Data[5];
extern unsigned char pData[6];
unsigned int distance;
#define TRIG P0_4
#define ECHO P0_5

/*********************************************************************
 * MACROS
 */

/*********************************************************************
 * CONSTANTS
 */

/*********************************************************************
 * TYPEDEFS
 */

/*********************************************************************
 * GLOBAL VARIABLES
 */

// This list should be filled with Application specific Cluster IDs.
const cId_t GenericApp_ClusterList[GENERICAPP_MAX_CLUSTERS] =
{
  GENERICAPP_CLUSTERID
};

const SimpleDescriptionFormat_t GenericApp_SimpleDesc =
{
  GENERICAPP_ENDPOINT,              //  int Endpoint;
  GENERICAPP_PROFID,                //  uint16 AppProfId[2];
  GENERICAPP_DEVICEID,              //  uint16 AppDeviceId[2];
  GENERICAPP_DEVICE_VERSION,        //  int   AppDevVer:4;
  GENERICAPP_FLAGS,                 //  int   AppFlags:4;
  GENERICAPP_MAX_CLUSTERS,          //  byte  AppNumInClusters;
  (cId_t *)GenericApp_ClusterList,  //  byte *pAppInClusterList;
  GENERICAPP_MAX_CLUSTERS,          //  byte  AppNumInClusters;
  (cId_t *)GenericApp_ClusterList   //  byte *pAppInClusterList;
};

// This is the Endpoint/Interface description.  It is defined here, but
// filled-in in GenericApp_Init().  Another way to go would be to fill
// in the structure here and make it a "const" (in code space).  The
// way it's defined in this sample app it is define in RAM.
endPointDesc_t GenericApp_epDesc;

/*********************************************************************
 * EXTERNAL VARIABLES
 */

/*********************************************************************
 * EXTERNAL FUNCTIONS
 */

/*********************************************************************
 * LOCAL VARIABLES
 */
byte GenericApp_TaskID;   // Task ID for internal task/event processing
                          // This variable will be received when
                          // GenericApp_Init() is called.
devStates_t GenericApp_NwkState;


byte GenericApp_TransID;  // This is the unique message ID (counter)

afAddrType_t GenericApp_DstAddr;

/*********************************************************************
 * LOCAL FUNCTIONS
 */
void GenericApp_ProcessZDOMsgs( zdoIncomingMsg_t *inMsg );
void GenericApp_HandleKeys( byte shift, byte keys );
void GenericApp_MessageMSGCB( afIncomingMSGPacket_t *pckt );
void GenericApp_SendTheMessage(UINT8 *PC_CMD, UINT8 Rx_Count);
UINT16 cal_crc(UINT8 *snd, UINT8 num);
void Read_Sense(void);
void Write_Sense(void);

void Temp(void);
void light_sensor(void);
void yanwu(void);
void huoyan(void);
void key(void);
void renti(void);
void cikong(void);

void Delay_bujin(uint Time);
void Delay_bujin1(uint Time);
void Delay1(unsigned int i);

void Revice_From_PC(unsigned char port, unsigned char event);


/*********************************************************************
 * NETWORK LAYER CALLBACKS
 */

/*********************************************************************
 * PUBLIC FUNCTIONS
 */

/*********************************************************************
 * @fn      GenericApp_Init
 *
 * @brief   Initialization function for the Generic App Task.
 *          This is called during initialization and should contain
 *          any application specific initialization (ie. hardware
 *          initialization/setup, table initialization, power up
 *          notificaiton ... ).
 *
 * @param   task_id - the ID assigned by OSAL.  This ID should be
 *                    used to send messages and set timers.
 *
 * @return  none
 */
void GenericApp_Init( byte task_id )
{
  //unsigned char Sensor_Data[12]={"pengjunfei"};
  static halUARTCfg_t uartConfig;
 
  GenericApp_TaskID = task_id;
  GenericApp_NwkState = DEV_INIT;
  GenericApp_TransID = 0;

  GenericApp_DstAddr.addrMode = (afAddrMode_t)AddrNotPresent;
  GenericApp_DstAddr.endPoint = 0;
  GenericApp_DstAddr.addr.shortAddr = 0;

  // Fill out the endpoint description.
  GenericApp_epDesc.endPoint = GENERICAPP_ENDPOINT;
  GenericApp_epDesc.task_id = &GenericApp_TaskID;
  GenericApp_epDesc.simpleDesc
            = (SimpleDescriptionFormat_t *)&GenericApp_SimpleDesc;
  GenericApp_epDesc.latencyReq = noLatencyReqs;

  // Register the endpoint description with the AF
  afRegister( &GenericApp_epDesc );

  // Register for all key events - This app will handle all key events
  RegisterForKeys( GenericApp_TaskID );

  // Update the display
#if defined ( LCD_SUPPORTED )
    HalLcdWriteString( "GenericApp", HAL_LCD_LINE_1 );
#endif

  ZDO_RegisterForZDOMsg( GenericApp_TaskID, End_Device_Bind_rsp );
  ZDO_RegisterForZDOMsg( GenericApp_TaskID, Match_Desc_rsp );
  
  
  /////////////////////////////////////////////////////////////////////
  uartConfig.configured = TRUE;
  uartConfig.baudRate = HAL_UART_BR_9600;                   //串口初始化
  uartConfig.flowControl = FALSE;
  uartConfig.callBackFunc = Revice_From_PC;               
  //uartConfig.intEnable=FALSE;
  HalUARTOpen(0,&uartConfig); 
   
  //P0SEL &= 0xCF; //初始化P0.4 P0.5口为通用I/O口 1100 1111
  //P0DIR |= 0x10; // 0001 0000
  //P0DIR &= 0xDF; // 1101 1111
  //P0_4 = 0;
  //P0_5 = 1; //P0.5初始化为高电平
  
}


/*********************************************************************
 * @fn      GenericApp_ProcessEvent
 *
 * @brief   Generic Application Task event processor.  This function
 *          is called to process all events for the task.  Events
 *          include timers, messages and any other user defined events.
 *
 * @param   task_id  - The OSAL assigned task ID.
 * @param   events - events to process.  This is a bit map and can
 *                   contain more than one event.
 *
 * @return  none
 */
UINT16 GenericApp_ProcessEvent( byte task_id, UINT16 events )
{
  afIncomingMSGPacket_t *MSGpkt;
  afDataConfirm_t *afDataConfirm;

  // Data Confirmation message fields
  byte sentEP;
  ZStatus_t sentStatus;
  byte sentTransID;       // This should match the value sent
  (void)task_id;  // Intentionally unreferenced parameter

  if ( events & SYS_EVENT_MSG )
  {
    MSGpkt = (afIncomingMSGPacket_t *)osal_msg_receive( GenericApp_TaskID );
    while ( MSGpkt )
    {
      switch ( MSGpkt->hdr.event )
      {
        case ZDO_CB_MSG:
          GenericApp_ProcessZDOMsgs( (zdoIncomingMsg_t *)MSGpkt );
          break;

        case KEY_CHANGE:
          GenericApp_HandleKeys( ((keyChange_t *)MSGpkt)->state, ((keyChange_t *)MSGpkt)->keys );
          break;

        case AF_DATA_CONFIRM_CMD:
          // This message is received as a confirmation of a data packet sent.
          // The status is of ZStatus_t type [defined in ZComDef.h]
          // The message fields are defined in AF.h
          afDataConfirm = (afDataConfirm_t *)MSGpkt;
          sentEP = afDataConfirm->endpoint;
          sentStatus = afDataConfirm->hdr.status;
          sentTransID = afDataConfirm->transID;
          (void)sentEP;
          (void)sentTransID;

          // Action taken when confirmation is received.
          if ( sentStatus != ZSuccess )
          {
            // The data wasn't delivered -- Do something
          }
          break;

        case AF_INCOMING_MSG_CMD:
          GenericApp_MessageMSGCB( MSGpkt );
          break;

        case ZDO_STATE_CHANGE:
          GenericApp_NwkState = (devStates_t)(MSGpkt->hdr.status);
          if ( (GenericApp_NwkState == DEV_ZB_COORD)
              || (GenericApp_NwkState == DEV_ROUTER)
              || (GenericApp_NwkState == DEV_END_DEVICE) )
          {
            // Start sending "the" message in a regular interval.
            osal_start_timerEx( GenericApp_TaskID,
                                GENERICAPP_SEND_MSG_EVT,
                                GENERICAPP_SEND_MSG_TIMEOUT );
            osal_set_event( GenericApp_TaskID,SEND_DATA_EVENT);
          }
          break;

        default:
          break;
      }

      // Release the memory
      osal_msg_deallocate( (uint8 *)MSGpkt );

      // Next
      MSGpkt = (afIncomingMSGPacket_t *)osal_msg_receive( GenericApp_TaskID );
    }

    // return unprocessed events
    return (events ^ SYS_EVENT_MSG);
  }

  // Send a message out - This event is generated by a timer
  //  (setup in GenericApp_Init()).
  if ( events & GENERICAPP_SEND_MSG_EVT )
  {
    // Send "the" message
    //GenericApp_SendTheMessage();

    // Setup to send message again
    osal_start_timerEx( GenericApp_TaskID,
                        GENERICAPP_SEND_MSG_EVT,
                        GENERICAPP_SEND_MSG_TIMEOUT );

    // return unprocessed events
    return (events ^ GENERICAPP_SEND_MSG_EVT);
  }

  /*if(events & SEND_DATA_EVENT)
  {
    
    //renti();
    //yanwu();
    //Temp();         //***********************************************************************
    //huoyan(); 
    //cikong();
    //light_sensor(); //***********************************************************************    
     
    //osal_start_timerEx(GenericApp_TaskID,SEND_DATA_EVENT,1000); //人体、磁控
    
    
    
    //key();
    //osal_start_timerEx(GenericApp_TaskID,SEND_DATA_EVENT,100); //按键
    if(Sensor_Kind == 0x01)
    {
      Temp();
      osal_start_timerEx(GenericApp_TaskID,SEND_DATA_EVENT,1000); 
    }
    if(Sensor_Kind == 0x03)
    {
      yanwu();
      osal_start_timerEx(GenericApp_TaskID,SEND_DATA_EVENT,1000); 
    }
    if(Sensor_Kind == 0x04)
    {
      light_sensor();
      osal_start_timerEx(GenericApp_TaskID,SEND_DATA_EVENT,1000); 
    }
       
    
    return(events ^ SEND_DATA_EVENT);
  
    
  }*/
  
  // Discard unknown events
  return 0;
}

/*********************************************************************
 * Event Generation Functions
 */

/*********************************************************************
 * @fn      GenericApp_ProcessZDOMsgs()
 *
 * @brief   Process response messages
 *
 * @param   none
 *
 * @return  none
 */
void GenericApp_ProcessZDOMsgs( zdoIncomingMsg_t *inMsg )
{
  switch ( inMsg->clusterID )
  {
    case End_Device_Bind_rsp:
      if ( ZDO_ParseBindRsp( inMsg ) == ZSuccess )
      {
        // Light LED
        //HalLedSet( HAL_LED_4, HAL_LED_MODE_ON );
      }
#if defined( BLINK_LEDS )
      else
      {
        // Flash LED to show failure
        //HalLedSet ( HAL_LED_4, HAL_LED_MODE_FLASH );
      }
#endif
      break;

    case Match_Desc_rsp:
      {
        ZDO_ActiveEndpointRsp_t *pRsp = ZDO_ParseEPListRsp( inMsg );
        if ( pRsp )
        {
          if ( pRsp->status == ZSuccess && pRsp->cnt )
          {
            GenericApp_DstAddr.addrMode = (afAddrMode_t)Addr16Bit;
            GenericApp_DstAddr.addr.shortAddr = pRsp->nwkAddr;
            // Take the first endpoint, Can be changed to search through endpoints
            GenericApp_DstAddr.endPoint = pRsp->epList[0];

            // Light LED
            //HalLedSet( HAL_LED_4, HAL_LED_MODE_ON );
          }
          osal_mem_free( pRsp );
        }
      }
      break;
  }
}

/*********************************************************************
 * @fn      GenericApp_HandleKeys
 *
 * @brief   Handles all key events for this device.
 *
 * @param   shift - true if in shift/alt.
 * @param   keys - bit field for key events. Valid entries:
 *                 HAL_KEY_SW_4
 *                 HAL_KEY_SW_3
 *                 HAL_KEY_SW_2
 *                 HAL_KEY_SW_1
 *
 * @return  none
 */
void GenericApp_HandleKeys( byte shift, byte keys )
{
  zAddrType_t dstAddr;

  // Shift is used to make each button/switch dual purpose.
  if ( shift )
  {
    if ( keys & HAL_KEY_SW_1 )
    {
     
    }
    if ( keys & HAL_KEY_SW_2 )
    {
    }
    if ( keys & HAL_KEY_SW_3 )
    {
    }
    if ( keys & HAL_KEY_SW_4 )
    {
    }
  }
  else
  {
    if ( keys & HAL_KEY_SW_1 )
    {
      // Since SW1 isn't used for anything else in this application...
#if defined( SWITCH1_BIND )
      // we can use SW1 to simulate SW2 for devices that only have one switch,
      keys |= HAL_KEY_SW_2;
#elif defined( SWITCH1_MATCH )
      // or use SW1 to simulate SW4 for devices that only have one switch
      keys |= HAL_KEY_SW_4;
#endif
    }

    if ( keys & HAL_KEY_SW_2 )
    {
      HalLedSet ( HAL_LED_4, HAL_LED_MODE_OFF );

      // Initiate an End Device Bind Request for the mandatory endpoint
      dstAddr.addrMode = Addr16Bit;
      dstAddr.addr.shortAddr = 0x0000; // Coordinator
      ZDP_EndDeviceBindReq( &dstAddr, NLME_GetShortAddr(),
                            GenericApp_epDesc.endPoint,
                            GENERICAPP_PROFID,
                            GENERICAPP_MAX_CLUSTERS, (cId_t *)GenericApp_ClusterList,
                            GENERICAPP_MAX_CLUSTERS, (cId_t *)GenericApp_ClusterList,
                            FALSE );
    }

    if ( keys & HAL_KEY_SW_3 )
    {
    }

    if ( keys & HAL_KEY_SW_4 )
    {
      HalLedSet ( HAL_LED_4, HAL_LED_MODE_OFF );
      // Initiate a Match Description Request (Service Discovery)
      dstAddr.addrMode = AddrBroadcast;
      dstAddr.addr.shortAddr = NWK_BROADCAST_SHORTADDR;
      ZDP_MatchDescReq( &dstAddr, NWK_BROADCAST_SHORTADDR,
                        GENERICAPP_PROFID,
                        GENERICAPP_MAX_CLUSTERS, (cId_t *)GenericApp_ClusterList,
                        GENERICAPP_MAX_CLUSTERS, (cId_t *)GenericApp_ClusterList,
                        FALSE );
    }
  }
}

/*********************************************************************
 * LOCAL FUNCTIONS
 */

/*********************************************************************
 * @fn      GenericApp_MessageMSGCB
 *
 * @brief   Data message processor callback.  This function processes
 *          any incoming data - probably from other devices.  So, based
 *          on cluster ID, perform the intended action.
 *
 * @param   none
 *
 * @return  none
 */
void GenericApp_MessageMSGCB( afIncomingMSGPacket_t *pkt )
{
 
  
  switch ( pkt->clusterId )
  {
    case GENERICAPP_CLUSTERID:
      osal_memcpy(buffer,pkt->cmd.Data,pkt->cmd.DataLength);
     

      if(buffer[0] == Sensor_Kind) //判断是否为本节点地址
      {
         //GenericApp_SendTheMessage(buffer, pkt->cmd.DataLength);
        HalLedSet( HAL_LED_2, HAL_LED_MODE_OFF );
        
          //Write_Sense();
          //Read_Sense();
          HalUARTWrite(0,buffer,pkt->cmd.DataLength);
      }
      HalLedBlink(HAL_LED_2,0,50,500);
      Delay1(8000);
      HalLedSet( HAL_LED_2, HAL_LED_MODE_ON );
      break;
  }
}


/*********************************************************************************************************
** 函数名称: cal_crc
** 功能描述: 计算CRC校验值
** 输　入: 需校验的字符串和长度
** 输出	 :  校验值双字节
** 全局变量: 无
** 调用模块: 
** 说明：
** 注意：
********************************************************************************************************/
UINT16 cal_crc(UINT8 *snd, UINT8 num)

{

   UINT8 i, j;

   UINT16 c,crc=0xFFFF;

   for(i = 0; i < num; i ++)

   {

       c = snd[i] & 0x00FF;

       crc ^= c;

       for(j = 0;j < 8; j ++)

       {

           if (crc & 0x0001)

           {

               crc>>=1;

               crc^=0xA001;

           }

           else crc>>=1;

       }

   }   

   return(crc);
}

void Write_Sense(void)
{
   UINT8 leng_w = 0;

       if(buffer[1] == 0x10)
       {
         //GenericApp_SendTheMessage(buffer, 11);
         
         leng_w = buffer[6] + 7;
	 Crc_buf[0]=((cal_crc(buffer, leng_w) >> 8)&0xff);  //取得CRC值的高8位
	 Crc_buf[1]=(cal_crc(buffer, leng_w) & 0xff);   //取得CRC值的低8位
	 if((buffer[leng_w] == Crc_buf[1]) && (buffer[leng_w + 1] == Crc_buf[0]))
         {
              GenericApp_SendTheMessage(buffer, (leng_w +2));
              
              if(buffer[3] == 0x28)
              {
                if(buffer[8] == 0x01)
                {
                  flag_6 = 1;
                }
                else
                {
                  flag_6 = 0;
                }
              } 
              
           
              if(buffer[3] == 0x3C)
              {
                if(buffer[8] == 0x01)
                {
                  flag_1 = 1;
                }
                else
                {
                  flag_1 = 0;
                }
              }
              
              //步进电机控制
              if(buffer[3] == 0x4A)
              {
                 HalUARTWrite(0,buffer,11);
             
                 
              }
              //开关量输出
              if(buffer[3] == 0x48)
              {
                
                   P0SEL &= 0xEF; //初始化P0.4口为通用I/O口
                   P0DIR |= 0x10;
                
                  if(buffer[8] == 0x02)
                  {
                     P0_4 = 0;  
                  }
                  if(buffer[8] == 0x01)
                  {
                     P0_4 = 1;
                  }
                  
              }
              

              
         }
       }
 
}



void Read_Sense(void)
{  
       if(buffer[1] == 0x03)
       {
         
	 Crc_buf[0]=((cal_crc(buffer, 6) >> 8)&0xff);  //取得CRC值的高8位
	 Crc_buf[1]=(cal_crc(buffer, 6) & 0xff);   //取得CRC值的低8位
	 if((buffer[6] == Crc_buf[1]) && (buffer[7] == Crc_buf[0]))
         {
                      
           //土壤温湿度
           if(buffer[3] == 0x4C)
           {   
              HalUARTWrite(0,buffer,8);
           }
           
           
         }  
           
           
       }
 
}

/*********************************************************************
 * @fn      GenericApp_SendTheMessage
 *
 * @brief   Send "the" message.
 *
 * @param   none
 *
 * @return  none
 */
void GenericApp_SendTheMessage(UINT8 *PC_CMD, UINT8 Rx_Count)
{
  
  UINT8 Temp[128];
  UINT8 i;

 for(i=0;i<Rx_Count;i++)
 {
   Temp[i]=PC_CMD[i];
 }
  
  afAddrType_t my_DstAddr;//定义一个目的地址结构体
  my_DstAddr.addrMode=Addr16Bit;//目的地址模式
  my_DstAddr.endPoint=GENERICAPP_ENDPOINT;//定义目的地址的端口号
  my_DstAddr.addr.shortAddr=0x0000; //定义目的地址的短地址,这里为x00000，表示直接发给协调器
  
  if ( AF_DataRequest( &my_DstAddr, &GenericApp_epDesc,
                       GENERICAPP_CLUSTERID,
                       Rx_Count,
                       Temp,
                       &GenericApp_TransID,
                       AF_DISCV_ROUTE, AF_DEFAULT_RADIUS ) == afStatus_SUCCESS )
  {
   HalLedBlink(HAL_LED_1,0,50,500);
   //HalLedBlink(HAL_LED_2,0,50,500);
  }
  else
  {
    // Error occurred in request to send.
  }
}


void Temp(void)
{
    unsigned char i;
    
    Read_Sensor();
    buffer[0] = 0x01;
    buffer[1] = 0x03;
    buffer[2] = 0x04;
    for(i = 0; i < 4; i++)
    {
        buffer[i+3]=Am2321_Data[i];
    }
    buffer[8]=((cal_crc(buffer, 7) >> 8)&0xff);  //取得CRC值的高8位
    buffer[7]=(cal_crc(buffer, 7) & 0xff);   //取得CRC值的低8位
    GenericApp_SendTheMessage(buffer, 9);
}

void light_sensor(void)
{
  temp=Get_002E_Data();                     //获取数据函数
  buffer[0] = 0x04;
  buffer[1] = 0x03;
  buffer[2] = 0x02;
  buffer[3] = ((temp >> 8) & 0xff);
  buffer[4] = temp & 0x00FF;
  buffer[6]=((cal_crc(buffer, 5) >> 8)&0xff);  //取得CRC值的高8位
  buffer[5]=(cal_crc(buffer, 5) & 0xff);   //取得CRC值的低8位
  GenericApp_SendTheMessage(buffer, 7);
}

void yanwu(void)
{    
        temp=Get_002E_Data();                     //获取数据函数
        buffer[0] = 0x03;
        buffer[1] = 0x03;
        buffer[2] = 0x02;
        buffer[3] = ((temp >> 8) & 0xff);
        buffer[4] = (temp & 0xff);
        buffer[6]=((cal_crc(buffer, 5) >> 8)&0xff);  //取得CRC值的高8位
	buffer[5]=(cal_crc(buffer, 5) & 0xff);   //取得CRC值的低8位
        GenericApp_SendTheMessage(buffer, 7);

  
    
}

void renti(void)
{
  //flag_1 = 1;
  P0SEL &= 0xEF; //1110 1111 初始化P0.4口为普通口
  P0DIR &= 0xEF; // 1110 1111
  P0_4 = 0;
 
  if(flag_1 == 1)
  {
    
     if(P0_4 == 1)
     {
     
       GenericApp_SendTheMessage(buffer_91, 11);
     }
   
     else
     {
        
        GenericApp_SendTheMessage(buffer_92, 11);           
      }
      
  }
}



/*********************************************************************
*********************************************************************/
void Delay_bujin(uint Time)
{
  unsigned char i;
  while(Time--)
  {
    for(i=0;i<80;i++)
     Delay_10us();
  }
}
void Delay_bujin1(uint Time)
{
  unsigned char i;
  while(Time--)
  {
    for(i=0;i<100;i++)
     Delay_10us();
  }
}
void Delay1(unsigned int i)//延时
{
 while(--i);              
}

/*********************************************************************
*********************************************************************/
/****************************************************************
*
*
*    从串口读取数据			
*
*
****************************************************************/


void Revice_From_PC(unsigned char port, unsigned char event)
{
   UINT8 Rx_Count;
  (void)port;
  unsigned char From_Pc_Cmd[128];
  
  if (event & (HAL_UART_RX_FULL | HAL_UART_RX_ABOUT_FULL | HAL_UART_RX_TIMEOUT))
  {
   Rx_Count = Hal_UART_RxBufLen ( 0 );
   HalUARTRead(0,From_Pc_Cmd,Rx_Count);  
   GenericApp_SendTheMessage(From_Pc_Cmd, Rx_Count);
   
  }
}