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
#include "ZDSecMgr.h"

#include "GenericApp.h"
#include "DebugTrace.h"
#include "bemfa_config.h"

#if !defined( WIN32 )
  #include "OnBoard.h"
#endif

/* HAL */
#include "hal_lcd.h"
#include "hal_led.h"
#include "hal_key.h"
#include "hal_uart.h"

#define UINT8 unsigned char


#define MLED1 P1_0
#define MLED2 P1_1
#define MLED3 P1_4
#define MLED4 P0_1
#define MLED5 P0_7
#define MLED6 P2_0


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
void Revice_From_PC(unsigned char port, unsigned char event);
void Delay_ms(unsigned int Time);

/* 巴法云网关辅助函数 */
static void bemfa_send_subscribe(void);
static void bemfa_process_rx(void);
static void bemfa_process_tx(void);
static void bemfa_tick(void);
static void bemfa_send_sensor_poll(void);
static void bemfa_send_lux_poll(void);
static void bemfa_publish_sensor(UINT16 humidity10, UINT16 temperature10);
static void bemfa_publish_lux(UINT16 lux);
static void bemfa_handle_sensor_rx(const UINT8 *data, UINT8 len);


unsigned char RF_buffer_1[15];
unsigned char buffer_1[15];
unsigned char flag_1,flag_11,flag_12;


unsigned char RF_buffer_2[15];
unsigned char buffer_2[15];
unsigned char flag_2 = 0;

unsigned char RF_buffer_3[15];
unsigned char buffer_3[15];
unsigned char flag_3,flag_31,flag_32;

unsigned char RF_buffer_4[15];
unsigned char buffer_4[15];
unsigned char flag_4,flag_41,flag_42;

unsigned char RF_buffer_5[15];
unsigned char buffer_5[15];
unsigned char flag_5 = 0;

unsigned char RF_buffer_6[15];
unsigned char buffer_6[15];
unsigned char flag_6;

unsigned char RF_buffer_7[15];
unsigned char buffer_7[15];
unsigned char flag_7,flag_71,flag_72;

unsigned char RF_buffer_8[15];
unsigned char buffer_8[15];
unsigned char flag_8;

unsigned char RF_buffer_9[15];
unsigned char buffer_9[15];
unsigned char flag_9;

unsigned char RF_buffer_A[15];
unsigned char buffer_A[15];
unsigned char flag_A,flag_A1,flag_A2;

unsigned char RF_buffer_B[15];
unsigned char buffer_B[15];
unsigned char flag_B;

unsigned char RF_buffer_C[15];
unsigned char buffer_C[15];
unsigned char flag_C;

unsigned char buffer_sensor[90];
unsigned char clear_buffer[30] = {0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0};

unsigned char buffer_91[15] = {0x09,0x10,0x00,0x48,0x00,0x01,0x02,0x00,0x01,0x0f,0xd8};
unsigned char buffer_92[15] = {0x09,0x10,0x00,0x48,0x00,0x01,0x02,0x00,0x02,0x4f,0xd9};

unsigned char Turang_data = 0; 
unsigned char Bujin_data = 0; 

#define SEND_DATA_EVENT 0x02
#define DATA_5 0x08
#define BEMFA_TICK_EVT 0x0010
#define BEMFA_TX_EVT   0x0020
#define BEMFA_RX_EVT   0x0040
#define BEMFA_POLL_EVT 0x0080
#define BEMFA_POLL_MS  10000
#define BEMFA_LUX_POLL_EVT 0x0100
#define BEMFA_LUX_TOPIC    "lux006"



void Delay_ms(unsigned int Time)//n ms延时
{
  unsigned char i;
  while(Time--)
  {
    for(i=0;i<100;i++)
     MicroWait(10);
  }
}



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

  // Device hardware initialization can be added here or in main() (Zmain.c).
  // If the hardware is application specific - add it here.
  // If the hardware is other parts of the device add it in main().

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
  //HalUARTWrite(0,Sensor_Data,10);

  /* 巴法云网关：先发一次订阅（WiFi 模块未就绪时由周期任务重发），并启动周期任务 */
  bemfa_send_subscribe();
  osal_start_timerEx( GenericApp_TaskID, BEMFA_TICK_EVT, 5000 );
  osal_start_timerEx( GenericApp_TaskID, BEMFA_POLL_EVT, BEMFA_POLL_MS );
  
  
  flag_2 = 0;
  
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
            osal_set_event( GenericApp_TaskID,DATA_5);
            if ( GenericApp_NwkState == DEV_ZB_COORD )
            {
              /* 协调器启动后持续允许新终端入网（含重启后的 7 号/新增 6 号） */
              NLME_PermitJoiningRequest(0xFF);
              ZDSecMgrPermitJoining(0xFF);
            }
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

  if(events & SEND_DATA_EVENT)
  {
    if(flag_2 != 0)
    {
      if(flag_2 == 3)
      {
        GenericApp_SendTheMessage(buffer_2, 8);
      }
      
      flag_2 ++;
      if(flag_2 == 7)
      {
        HalUARTWrite(0,clear_buffer,7);
        flag_2 = 0;
      }
    }
    
    
    if(flag_5 != 0)
    {
      GenericApp_SendTheMessage(buffer_5, 11);
      flag_5 ++;
      if(flag_5 == 7)
      {
        HalUARTWrite(0,clear_buffer,11);
        flag_5 = 0;
      }
    }
    
    if(flag_6 != 0)
    {
      GenericApp_SendTheMessage(buffer_6, 11);
      flag_6 ++;
      if(flag_6 == 7)
      {
        HalUARTWrite(0,clear_buffer,11);
        flag_6 = 0;
      }
    }
    
    if(flag_7 != 0)
    {
      GenericApp_SendTheMessage(buffer_7, 11);
      flag_7 ++;
      if(flag_7 == 7)
      {
        HalUARTWrite(0,clear_buffer,11);
        flag_7 = 0;
      }
    }
    
    osal_start_timerEx(GenericApp_TaskID,SEND_DATA_EVENT,1000);
    return(events ^ SEND_DATA_EVENT);
  }
   if(events & DATA_5)
   {
     
     if(flag_1 != flag_11)
     {
       flag_12 = 1;
     }
     else
     {
       flag_12 = 0;
     }
     flag_11 = flag_1;
     
     
     
     if(flag_3 != flag_31)
     {
       flag_32 = 1;
     }
     else
     {
       flag_32 = 0;
     }
     flag_31 = flag_3;
     
     
     if(flag_4 != flag_41)
     {
       flag_42 = 1;
     }
     else
     {
       flag_42 = 0;
     }
     flag_41 = flag_4;
     
    
     
     osal_start_timerEx(GenericApp_TaskID,DATA_5,5000);
     return(events ^ DATA_5);
   }
  
  if ( events & BEMFA_RX_EVT )
  {
    bemfa_process_rx();
    return (events ^ BEMFA_RX_EVT);
  }

  if ( events & BEMFA_TX_EVT )
  {
    bemfa_process_tx();
    return (events ^ BEMFA_TX_EVT);
  }

  if ( events & BEMFA_TICK_EVT )
  {
    bemfa_tick();
    return (events ^ BEMFA_TICK_EVT);
  }

  if ( events & BEMFA_POLL_EVT )
  {
    bemfa_send_sensor_poll();
    osal_start_timerEx( GenericApp_TaskID, BEMFA_POLL_EVT, BEMFA_POLL_MS );
    osal_start_timerEx( GenericApp_TaskID, BEMFA_LUX_POLL_EVT, 500 );
    return (events ^ BEMFA_POLL_EVT);
  }

  if ( events & BEMFA_LUX_POLL_EVT )
  {
    bemfa_send_lux_poll();
    return (events ^ BEMFA_LUX_POLL_EVT);
  }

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
        HalLedSet( HAL_LED_4, HAL_LED_MODE_ON );
      }
#if defined( BLINK_LEDS )
      else
      {
        // Flash LED to show failure
        HalLedSet ( HAL_LED_4, HAL_LED_MODE_FLASH );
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
            HalLedSet( HAL_LED_4, HAL_LED_MODE_ON );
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
    if ( keys & HAL_KEY_SW_1 )//U1的UP  DOWN 有反应
    {
      HalLcdWriteString( "GenericApp1", HAL_LCD_LINE_3 );
      
      MLED1 = 1;
      MLED2 = 1;
      MLED3 = 1;
      MLED5 = 0;
      MLED6 = 1;
   
      
      
      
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
      //HalLedSet ( HAL_LED_4, HAL_LED_MODE_OFF );
      HalLcdWriteString( "GenericApp2", HAL_LCD_LINE_3 );//U1的左，右，按压有反应
      
      MLED1 = 0;
      MLED2 = 0;
      MLED3 = 0;
      MLED5 = 1;
      MLED6 = 0;
      
      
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
      HalLcdWriteString( "GenericApp3", HAL_LCD_LINE_3 );
    }

    if ( keys & HAL_KEY_SW_4 )
    {
      HalLcdWriteString( "GenericApp4", HAL_LCD_LINE_3 );
      //HalLedSet ( HAL_LED_4, HAL_LED_MODE_OFF );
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
  /* 巴法云网关模式：终端返回的 Modbus 应答不再透传到串口，避免污染巴法云文本协议 */
  if ( pkt->clusterId == GENERICAPP_CLUSTERID )
  {
    bemfa_handle_sensor_rx(pkt->cmd.Data, pkt->cmd.DataLength);
    HalLedSet( HAL_LED_2, HAL_LED_MODE_OFF );
    Delay_ms(2);
    HalLedSet( HAL_LED_2, HAL_LED_MODE_ON );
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
  my_DstAddr.addrMode=AddrBroadcast;//目的地址模式
  my_DstAddr.endPoint=GENERICAPP_ENDPOINT;//定义目的地址的端口号
  my_DstAddr.addr.shortAddr=0xFFFF; //定义目的地址的短地址
  
  if ( AF_DataRequest( &my_DstAddr, &GenericApp_epDesc,
                       GENERICAPP_CLUSTERID,
                       Rx_Count,
                       Temp,
                       &GenericApp_TransID,
                       AF_DISCV_ROUTE, AF_DEFAULT_RADIUS ) == afStatus_SUCCESS )
  {
    HalLedBlink(HAL_LED_1,0,50,500);
    HalLedBlink(HAL_LED_2,0,50,500);
  }
  else
  {
    // Error occurred in request to send.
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




/*********************************************************************
*********************************************************************/
/****************************************************************
*
*
*    从串口读取数据			
*
*
****************************************************************/


/*********************************************************************
 * 巴法云 TCP 网关（5 号协调器）
 * 串口 9600 接 HLK-RM04；ZigBee 侧仍是原 Modbus 透明广播。
 * 云端 cmd=2 指令 -> Modbus RTU 写 0x005A -> 广播给 4 号节点；
 * 指令全部发出后向对应主题发布 ack#<指令> 报文。
 *********************************************************************/

#define BEMFA_RXFIFO_SIZE   160
#define BEMFA_LINE_MAX      110
#define BEMFA_MODBUS_QMAX   4

static volatile UINT8  bemfa_rb[BEMFA_RXFIFO_SIZE];
static volatile UINT16 bemfa_rb_head = 0;
static volatile UINT16 bemfa_rb_tail = 0;

static char  bemfa_line[BEMFA_LINE_MAX];
static UINT8 bemfa_line_len = 0;
static char  bemfa_txbuf[100];

static UINT8 bemfa_modbus_q[BEMFA_MODBUS_QMAX][13];
static UINT8 bemfa_modbus_len[BEMFA_MODBUS_QMAX];
static UINT8 bemfa_q_count = 0;

static UINT8 bemfa_ack_pending = 0;
static char  bemfa_ack_topic[12];
static char  bemfa_ack_msg[12];

static UINT8 bemfa_subscribed = 0;
static UINT8 bemfa_tick_count = 0;

static UINT8 bemfa_str_len(const char *s)
{
  UINT8 n = 0;
  while (s[n] != '\0' && n < 250)
  {
    n++;
  }
  return n;
}

static void bemfa_append(char *dst, UINT8 *len, const char *src)
{
  while (*src != '\0' && *len < 96)
  {
    dst[(*len)++] = *src++;
  }
}

static void bemfa_send_subscribe(void)
{
  UINT8 n = 0;
  bemfa_append(bemfa_txbuf, &n, "cmd=1&uid=");
  bemfa_append(bemfa_txbuf, &n, BEMFA_UID);
  bemfa_append(bemfa_txbuf, &n, "&topic=");
  bemfa_append(bemfa_txbuf, &n, BEMFA_SUB_TOPICS);
  bemfa_append(bemfa_txbuf, &n, ",motor008");  /* 8 号直流电机控制主题 */
  bemfa_append(bemfa_txbuf, &n, "\r\n");
  HalUARTWrite(0, (UINT8 *)bemfa_txbuf, n);
}

static void bemfa_send_ping(void)
{
  UINT8 n = 0;
  bemfa_append(bemfa_txbuf, &n, "ping\r\n");
  HalUARTWrite(0, (UINT8 *)bemfa_txbuf, n);
}

static void bemfa_set_ack(const char *topic, const char *msg)
{
  UINT8 i = 0;
  while (topic[i] != '\0' && i < 11)
  {
    bemfa_ack_topic[i] = topic[i];
    i++;
  }
  bemfa_ack_topic[i] = '\0';
  i = 0;
  while (msg[i] != '\0' && i < 11)
  {
    bemfa_ack_msg[i] = msg[i];
    i++;
  }
  bemfa_ack_msg[i] = '\0';
  bemfa_ack_pending = 1;
}

static void bemfa_publish_ack(void)
{
  UINT8 n = 0;
  bemfa_append(bemfa_txbuf, &n, "cmd=2&uid=");
  bemfa_append(bemfa_txbuf, &n, BEMFA_UID);
  bemfa_append(bemfa_txbuf, &n, "&topic=");
  bemfa_append(bemfa_txbuf, &n, bemfa_ack_topic);
  bemfa_append(bemfa_txbuf, &n, "&msg=ack#");
  bemfa_append(bemfa_txbuf, &n, bemfa_ack_msg);
  bemfa_append(bemfa_txbuf, &n, "\r\n");
  HalUARTWrite(0, (UINT8 *)bemfa_txbuf, n);
}

static UINT8 bemfa_sens_rx[12];
static UINT8 bemfa_sens_len = 0;

static void bemfa_append_char(char *dst, UINT8 *len, char c)
{
  if (*len < 96)
  {
    dst[(*len)++] = c;
  }
}

static void bemfa_append_tenths(char *dst, UINT8 *len, UINT16 v)
{
  if (v >= 1000)
  {
    bemfa_append_char(dst, len, (char)('0' + ((v / 1000) % 10)));
  }
  if (v >= 100)
  {
    bemfa_append_char(dst, len, (char)('0' + ((v / 100) % 10)));
  }
  bemfa_append_char(dst, len, (char)('0' + ((v / 10) % 10)));
  bemfa_append_char(dst, len, '.');
  bemfa_append_char(dst, len, (char)('0' + (v % 10)));
}

static void bemfa_append_u16(char *dst, UINT8 *len, UINT16 v)
{
  if (v >= 10000)
  {
    bemfa_append_char(dst, len, (char)('0' + ((v / 10000) % 10)));
  }
  if (v >= 1000)
  {
    bemfa_append_char(dst, len, (char)('0' + ((v / 1000) % 10)));
  }
  if (v >= 100)
  {
    bemfa_append_char(dst, len, (char)('0' + ((v / 100) % 10)));
  }
  if (v >= 10)
  {
    bemfa_append_char(dst, len, (char)('0' + ((v / 10) % 10)));
  }
  bemfa_append_char(dst, len, (char)('0' + (v % 10)));
}

/* 向 dht004 发布 7 号节点温湿度：on#<温度>#<湿度>（单位 0.1，一位小数） */
static void bemfa_publish_sensor(UINT16 humidity10, UINT16 temperature10)
{
  UINT8 n = 0;
  if (humidity10 > 1000 || temperature10 > 800 ||
      (humidity10 == 0 && temperature10 == 0))
  {
    return;
  }
  bemfa_append(bemfa_txbuf, &n, "cmd=2&uid=");
  bemfa_append(bemfa_txbuf, &n, BEMFA_UID);
  bemfa_append(bemfa_txbuf, &n, "&topic=dht004&msg=on#");
  bemfa_append_tenths(bemfa_txbuf, &n, temperature10);
  bemfa_append_char(bemfa_txbuf, &n, '#');
  bemfa_append_tenths(bemfa_txbuf, &n, humidity10);
  bemfa_append(bemfa_txbuf, &n, "\r\n");
  HalUARTWrite(0, (UINT8 *)bemfa_txbuf, n);
}

/* 向 lux006 发布 6 号节点光敏值：on#<lux> */
static void bemfa_publish_lux(UINT16 lux)
{
  UINT8 n = 0;
  bemfa_append(bemfa_txbuf, &n, "cmd=2&uid=");
  bemfa_append(bemfa_txbuf, &n, BEMFA_UID);
  bemfa_append(bemfa_txbuf, &n, "&topic=");
  bemfa_append(bemfa_txbuf, &n, BEMFA_LUX_TOPIC);
  bemfa_append(bemfa_txbuf, &n, "&msg=on#");
  bemfa_append_u16(bemfa_txbuf, &n, lux);
  bemfa_append(bemfa_txbuf, &n, "\r\n");
  HalUARTWrite(0, (UINT8 *)bemfa_txbuf, n);
}

/* 广播读 7 号节点 STC 的 0x0014 温湿度寄存器（2 个寄存器） */
static void bemfa_send_sensor_poll(void)
{
  static UINT8 poll_frame[8];
  UINT16 crc;
  poll_frame[0] = 0x07;
  poll_frame[1] = 0x03;
  poll_frame[2] = 0x00;
  poll_frame[3] = 0x14;
  poll_frame[4] = 0x00;
  poll_frame[5] = 0x02;
  crc = cal_crc(poll_frame, 6);
  poll_frame[6] = (UINT8)(crc & 0xFF);
  poll_frame[7] = (UINT8)((crc >> 8) & 0xFF);
  GenericApp_SendTheMessage(poll_frame, 8);
}

/* 广播读 6 号节点 STC 的 0x002A 光敏寄存器（1 个寄存器） */
static void bemfa_send_lux_poll(void)
{
  static UINT8 lux_frame[8];
  UINT16 crc;
  lux_frame[0] = 0x06;
  lux_frame[1] = 0x03;
  lux_frame[2] = 0x00;
  lux_frame[3] = 0x2A;
  lux_frame[4] = 0x00;
  lux_frame[5] = 0x01;
  crc = cal_crc(lux_frame, 6);
  lux_frame[6] = (UINT8)(crc & 0xFF);
  lux_frame[7] = (UINT8)((crc >> 8) & 0xFF);
  GenericApp_SendTheMessage(lux_frame, 8);
}

/* 汇聚 7 号温湿度应答 07 03 04 HH HH TT TT CRC CRC 与 6 号光敏应答 06 03 02 LL LL CRC CRC 并发布 */
static void bemfa_handle_sensor_rx(const UINT8 *data, UINT8 len)
{
  UINT8 i;
  UINT8 frame_len;
  UINT16 crc, val0, val1;

  for (i = 0; i < len && bemfa_sens_len < sizeof(bemfa_sens_rx); i++)
  {
    bemfa_sens_rx[bemfa_sens_len++] = data[i];
  }
  while (bemfa_sens_len > 0)
  {
    if (bemfa_sens_rx[0] == 0x07)
    {
      frame_len = 9;
    }
    else if (bemfa_sens_rx[0] == 0x06)
    {
      frame_len = 7;
    }
    else
    {
      frame_len = 0;
    }
    if (frame_len == 0)
    {
      for (i = 1; i < bemfa_sens_len; i++)
      {
        bemfa_sens_rx[i - 1] = bemfa_sens_rx[i];
      }
      bemfa_sens_len--;
      continue;
    }
    if (bemfa_sens_len < frame_len)
    {
      break;
    }
    if (frame_len == 9)
    {
      if (bemfa_sens_rx[1] != 0x03 || bemfa_sens_rx[2] != 0x04)
      {
        for (i = 1; i < bemfa_sens_len; i++)
        {
          bemfa_sens_rx[i - 1] = bemfa_sens_rx[i];
        }
        bemfa_sens_len--;
        continue;
      }
      crc = cal_crc(bemfa_sens_rx, 7);
      if (bemfa_sens_rx[7] != (UINT8)(crc & 0xFF) ||
          bemfa_sens_rx[8] != (UINT8)((crc >> 8) & 0xFF))
      {
        for (i = 1; i < bemfa_sens_len; i++)
        {
          bemfa_sens_rx[i - 1] = bemfa_sens_rx[i];
        }
        bemfa_sens_len--;
        continue;
      }
      val0 = ((UINT16)bemfa_sens_rx[3] << 8) | bemfa_sens_rx[4];
      val1 = ((UINT16)bemfa_sens_rx[5] << 8) | bemfa_sens_rx[6];
      bemfa_publish_sensor(val0, val1);
    }
    else
    {
      if (bemfa_sens_rx[1] != 0x03 || bemfa_sens_rx[2] != 0x02)
      {
        for (i = 1; i < bemfa_sens_len; i++)
        {
          bemfa_sens_rx[i - 1] = bemfa_sens_rx[i];
        }
        bemfa_sens_len--;
        continue;
      }
      crc = cal_crc(bemfa_sens_rx, 5);
      if (bemfa_sens_rx[5] != (UINT8)(crc & 0xFF) ||
          bemfa_sens_rx[6] != (UINT8)((crc >> 8) & 0xFF))
      {
        for (i = 1; i < bemfa_sens_len; i++)
        {
          bemfa_sens_rx[i - 1] = bemfa_sens_rx[i];
        }
        bemfa_sens_len--;
        continue;
      }
      val0 = ((UINT16)bemfa_sens_rx[3] << 8) | bemfa_sens_rx[4];
      bemfa_publish_lux(val0);
    }
    for (i = frame_len; i < bemfa_sens_len; i++)
    {
      bemfa_sens_rx[i - frame_len] = bemfa_sens_rx[i];
    }
    bemfa_sens_len = (UINT8)(bemfa_sens_len - frame_len);
  }
  if (bemfa_sens_len >= sizeof(bemfa_sens_rx))
  {
    bemfa_sens_len = 0;
  }
}

/* 写入一条 Modbus 写寄存器数据（4 号节点，功能码 0x10，起始 0x005A，2 个寄存器） */
static void bemfa_enqueue(UINT8 d0, UINT8 d1, UINT8 d2, UINT8 d3)
{
  UINT8 *frame;
  UINT16 crc;

  if (bemfa_q_count >= BEMFA_MODBUS_QMAX)
  {
    return;
  }
  frame = bemfa_modbus_q[bemfa_q_count];
  frame[0] = 0x04;  /* 4 号节点地址 */
  frame[1] = 0x10;  /* 写多个保持寄存器 */
  frame[2] = 0x00;
  frame[3] = 0x5A;
  frame[4] = 0x00;
  frame[5] = 0x02;
  frame[6] = 0x04;
  frame[7] = d0;
  frame[8] = d1;
  frame[9] = d2;
  frame[10] = d3;
  crc = cal_crc(frame, 11);
  frame[11] = (UINT8)(crc & 0xFF);
  frame[12] = (UINT8)((crc >> 8) & 0xFF);
  bemfa_modbus_len[bemfa_q_count] = 13;
  bemfa_q_count++;
  if (bemfa_q_count == 1)
  {
    osal_set_event(GenericApp_TaskID, BEMFA_TX_EVT);
  }
}

/* 直流电机控制帧入队（8 号节点，写 0x0048 寄存器，1 个寄存器：01 开 / 02 关） */
static void bemfa_enqueue_motor(UINT8 on)
{
  UINT8 *frame;
  UINT16 crc;

  if (bemfa_q_count >= BEMFA_MODBUS_QMAX)
  {
    return;
  }
  frame = bemfa_modbus_q[bemfa_q_count];
  frame[0] = 0x08;  /* 8 号节点地址 */
  frame[1] = 0x10;
  frame[2] = 0x00;
  frame[3] = 0x48;
  frame[4] = 0x00;
  frame[5] = 0x01;
  frame[6] = 0x02;
  frame[7] = 0x00;
  frame[8] = on ? 0x01 : 0x02;
  crc = cal_crc(frame, 9);
  frame[9] = (UINT8)(crc & 0xFF);
  frame[10] = (UINT8)((crc >> 8) & 0xFF);
  bemfa_modbus_len[bemfa_q_count] = 11;
  bemfa_q_count++;
  if (bemfa_q_count == 1)
  {
    osal_set_event(GenericApp_TaskID, BEMFA_TX_EVT);
  }
}

static void bemfa_send_first_frame(void)
{
  UINT8 i, j;

  GenericApp_SendTheMessage(bemfa_modbus_q[0], bemfa_modbus_len[0]);

  for (i = 0; i < BEMFA_MODBUS_QMAX - 1; i++)
  {
    for (j = 0; j < 13; j++)
    {
      bemfa_modbus_q[i][j] = bemfa_modbus_q[i + 1][j];
    }
    bemfa_modbus_len[i] = bemfa_modbus_len[i + 1];
  }
  if (bemfa_q_count > 0)
  {
    bemfa_q_count--;
  }
}

static void bemfa_process_tx(void)
{
  if (bemfa_q_count == 0)
  {
    if (bemfa_ack_pending)
    {
      bemfa_ack_pending = 0;
      bemfa_publish_ack();
    }
    return;
  }

  bemfa_send_first_frame();

  if (bemfa_q_count > 0)
  {
    osal_start_timerEx(GenericApp_TaskID, BEMFA_TX_EVT, 300);
  }
  else if (bemfa_ack_pending)
  {
    bemfa_ack_pending = 0;
    bemfa_publish_ack();
  }
}

static UINT8 bemfa_hex_nibble(char c)
{
  if (c >= '0' && c <= '9')
  {
    return (UINT8)(c - '0');
  }
  if (c >= 'a' && c <= 'f')
  {
    return (UINT8)(c - 'a' + 10);
  }
  if (c >= 'A' && c <= 'F')
  {
    return (UINT8)(c - 'A' + 10);
  }
  return 0xFF;
}

static void bemfa_handle_ring(char *msg)
{
  if ((msg[0] == 'o' || msg[0] == 'O') && (msg[1] == 'n' || msg[1] == 'N') && msg[2] == '\0')
  {
    bemfa_enqueue(0x01, 0x01, 0x00, 0x00);
    bemfa_set_ack("ring", "on");
  }
  else if ((msg[0] == 'o' || msg[0] == 'O') && (msg[1] == 'f' || msg[1] == 'F') &&
           (msg[2] == 'f' || msg[2] == 'F') && msg[3] == '\0')
  {
    bemfa_enqueue(0x01, 0x00, 0x01, 0x00);
    bemfa_set_ack("ring", "off");
  }
}

static void bemfa_handle_rgb(char *msg)
{
  UINT8 r, g, b, i;
  char lower[8];

  if ((msg[0] == 'o' || msg[0] == 'O') && (msg[1] == 'n' || msg[1] == 'N') && msg[2] == '\0')
  {
    bemfa_enqueue(0x02, 0x01, 0x00, 0x00);
    bemfa_enqueue(0x03, 0x01, 0x00, 0x00);
    bemfa_enqueue(0x04, 0x01, 0x00, 0x00);
    bemfa_set_ack("rgb", "on");
    return;
  }
  if ((msg[0] == 'o' || msg[0] == 'O') && (msg[1] == 'f' || msg[1] == 'F') &&
      (msg[2] == 'f' || msg[2] == 'F') && msg[3] == '\0')
  {
    bemfa_enqueue(0x00, 0x00, 0x00, 0x00);
    bemfa_set_ack("rgb", "off");
    return;
  }

  /* 6 位十六进制颜色：每路按开/关处理（非 0 即开） */
  for (i = 0; i < 6; i++)
  {
    if (msg[i] == '\0' || bemfa_hex_nibble(msg[i]) == 0xFF)
    {
      return;
    }
    if (msg[i] >= 'A' && msg[i] <= 'F')
    {
      lower[i] = (char)(msg[i] - 'A' + 'a');
    }
    else
    {
      lower[i] = msg[i];
    }
  }
  if (msg[6] != '\0')
  {
    return;
  }
  lower[6] = '\0';

  r = (UINT8)((bemfa_hex_nibble(lower[0]) << 4) | bemfa_hex_nibble(lower[1]));
  g = (UINT8)((bemfa_hex_nibble(lower[2]) << 4) | bemfa_hex_nibble(lower[3]));
  b = (UINT8)((bemfa_hex_nibble(lower[4]) << 4) | bemfa_hex_nibble(lower[5]));

  if (r == 0 && g == 0 && b == 0)
  {
    bemfa_enqueue(0x00, 0x00, 0x00, 0x00);
  }
  else
  {
    bemfa_enqueue(0x02, r ? 0x01 : 0x00, r ? 0x00 : 0x01, 0x00);
    bemfa_enqueue(0x03, g ? 0x01 : 0x00, g ? 0x00 : 0x01, 0x00);
    bemfa_enqueue(0x04, b ? 0x01 : 0x00, b ? 0x00 : 0x01, 0x00);
  }
  bemfa_set_ack("rgb", lower);
}

static void bemfa_handle_motor(char *msg)
{
  if ((msg[0] == 'o' || msg[0] == 'O') && (msg[1] == 'n' || msg[1] == 'N') && msg[2] == '\0')
  {
    bemfa_enqueue_motor(1);
    bemfa_set_ack("motor008", "on");
  }
  else if ((msg[0] == 'o' || msg[0] == 'O') && (msg[1] == 'f' || msg[1] == 'F') &&
           (msg[2] == 'f' || msg[2] == 'F') && msg[3] == '\0')
  {
    bemfa_enqueue_motor(0);
    bemfa_set_ack("motor008", "off");
  }
}

/* 从一行文本中提取 key=value 的 value（以 & 结束） */
static UINT8 bemfa_extract(const char *line, const char *key, char *out, UINT8 out_size)
{
  UINT16 i = 0;
  UINT8 klen, j, match;

  klen = bemfa_str_len(key);
  out[0] = '\0';
  while (line[i] != '\0')
  {
    match = 1;
    for (j = 0; j < klen; j++)
    {
      if (line[i + j] != key[j])
      {
        match = 0;
        break;
      }
    }
    if (match)
    {
      i += klen;
      j = 0;
      while (line[i] != '\0' && line[i] != '&' && line[i] != '\r' && line[i] != '\n' &&
             j < (UINT8)(out_size - 1))
      {
        out[j++] = line[i++];
      }
      out[j] = '\0';
      return j;
    }
    i++;
  }
  return 0;
}

static void bemfa_handle_line(char *line)
{
  char topic[10];
  char msg[16];

  if (line[0] == 'c' && line[1] == 'm' && line[2] == 'd' && line[3] == '=' && line[4] == '1')
  {
    if (line[5] == '&')
    {
      bemfa_subscribed = 1;  /* cmd=1&res=1 订阅成功 */
    }
    return;
  }

  if (!(line[0] == 'c' && line[1] == 'm' && line[2] == 'd' && line[3] == '=' && line[4] == '2'))
  {
    return;
  }
  if (bemfa_extract(line, "topic=", topic, sizeof(topic)) == 0)
  {
    return;
  }
  if (bemfa_extract(line, "msg=", msg, sizeof(msg)) == 0)
  {
    return;
  }
  /* 忽略自己发布的 ack# 回执回显 */
  if (msg[0] == 'a' && msg[1] == 'c' && msg[2] == 'k' && msg[3] == '#')
  {
    return;
  }

  if (topic[0] == 'r' && topic[1] == 'i' && topic[2] == 'n' && topic[3] == 'g' && topic[4] == '\0')
  {
    bemfa_handle_ring(msg);
  }
  else if (topic[0] == 'r' && topic[1] == 'g' && topic[2] == 'b' && topic[3] == '\0')
  {
    bemfa_handle_rgb(msg);
  }
  else if (topic[0] == 'm' && topic[1] == 'o' && topic[2] == 't' && topic[3] == 'o' &&
           topic[4] == 'r' && topic[5] == '0' && topic[6] == '0' && topic[7] == '8' &&
           topic[8] == '\0')
  {
    bemfa_handle_motor(msg);
  }
}

static void bemfa_process_rx(void)
{
  UINT8 ch;
  while (bemfa_rb_tail != bemfa_rb_head)
  {
    ch = bemfa_rb[bemfa_rb_tail];
    bemfa_rb_tail = (UINT16)((bemfa_rb_tail + 1) % BEMFA_RXFIFO_SIZE);
    if (ch == '\n')
    {
      bemfa_line[bemfa_line_len] = '\0';
      if (bemfa_line_len > 0)
      {
        bemfa_handle_line(bemfa_line);
      }
      bemfa_line_len = 0;
    }
    else if (ch != '\r')
    {
      if (bemfa_line_len < (BEMFA_LINE_MAX - 1))
      {
        bemfa_line[bemfa_line_len++] = (char)ch;
      }
      else
      {
        bemfa_line_len = 0;
      }
    }
  }
}

/* 每 5 秒执行：未订阅或每 60 秒重发订阅；每 60 秒中间发一次心跳 ping */
static void bemfa_tick(void)
{
  bemfa_tick_count++;
  if (!bemfa_subscribed || (bemfa_tick_count % 12) == 0)
  {
    bemfa_send_subscribe();
  }
  if ((bemfa_tick_count % 12) == 6)
  {
    bemfa_send_ping();
  }
  osal_start_timerEx(GenericApp_TaskID, BEMFA_TICK_EVT, 5000);
}

void Revice_From_PC(unsigned char port, unsigned char event)
{
  UINT8 buf[32];
  UINT8 n, i;
  UINT16 next;
  (void)port;

  if (event & (HAL_UART_RX_FULL | HAL_UART_RX_ABOUT_FULL | HAL_UART_RX_TIMEOUT))
  {
    n = Hal_UART_RxBufLen(0);
    if (n == 0)
    {
      return;
    }
    if (n > sizeof(buf))
    {
      n = sizeof(buf);
    }
    HalUARTRead(0, buf, n);
    for (i = 0; i < n; i++)
    {
      next = (UINT16)((bemfa_rb_head + 1) % BEMFA_RXFIFO_SIZE);
      if (next != bemfa_rb_tail)
      {
        bemfa_rb[bemfa_rb_head] = buf[i];
        bemfa_rb_head = next;
      }
    }
    osal_set_event(GenericApp_TaskID, BEMFA_RX_EVT);
  }
}

