/********************************** (C) COPYRIGHT *******************************
 * File Name          : UsbHid.c
 * Author             : WCH / project
 * Version            : V1.2
 * Description        : USB HID ���̴���㣺��׼ HID Boot Keyboard��
 *                      EP1 IN(0x81) �ϱ� 8 �ֽڼ��̱�����EP1 OUT(0x01) �� 1 �ֽ�
 *                      LED ���������ƶ˵� 64 �ֽڡ�
 *                      ����ɨ��/��������/��Ч�� Kbd.c ����ִ���ģʽ���á�
 *******************************************************************************/

#include <string.h>
#include "CH58x_common.h"
#include "CH58x_usbdev.h"
#include "Kbd.h"
#include "UsbHid.h"
#include "Consumer.h"
#include "Vial.h"

// Interface 0 remains the HID boot keyboard; interface 1 carries Vial raw HID.
#define USB_INTERFACE_MAX_NUM        3
#define USB_INTERFACE_MAX_INDEX      2

#define DevEP0SIZE    0x40
#define DevEP1SIZE    0x08      // �˵�1(�������뱨��)������ = ���̱������� = 8�ֽ�
#define DevEP2SIZE    0x20
#define DevEP3SIZE    0x08      // EP3: Consumer Control report

/*********************************************************************
 * �豸������ / ���������� / ����������
 ********************************************************************/
// �豸������
static const uint8_t MyDevDescr[] = {0x12,0x01,0x10,0x01,0x00,0x00,0x00,DevEP0SIZE,0x3d,0x41,0x07,0x21,0x00,0x00,0x01,0x02,0x00,0x01};

/* HID�౨������������׼����
 * ���뱨��8�ֽڣ�[���μ�][����][����1][����2][����3][����4][����5][����6]
 * �������1�ֽڣ�LEDָʾ��(NumLock/CapsLock/ScrollLock/Compose/Kana)
 */
static const uint8_t HIDDescr[] = {
    0x05, 0x01,             // Usage Page (Generic Desktop)
    0x09, 0x06,             // Usage (Keyboard)
    0xA1, 0x01,             // Collection (Application)
    //--------- ���μ��ֽ� ---------
    0x05, 0x07,             //   Usage Page (Keyboard/Keypad)
    0x19, 0xE0,             //   Usage Minimum (224: ��Ctrl)
    0x29, 0xE7,             //   Usage Maximum (231: ��GUI)
    0x15, 0x00,             //   Logical Minimum (0)
    0x25, 0x01,             //   Logical Maximum (1)
    0x75, 0x01,             //   Report Size (1)
    0x95, 0x08,             //   Report Count (8)
    0x81, 0x02,             //   Input (Data,Var,Abs)
    //--------- �����ֽ� ---------
    0x95, 0x01,             //   Report Count (1)
    0x75, 0x08,             //   Report Size (8)
    0x81, 0x01,             //   Input (Const)
    //--------- LED������� ---------
    0x95, 0x05,             //   Report Count (5)
    0x75, 0x01,             //   Report Size (1)
    0x05, 0x08,             //   Usage Page (LEDs)
    0x19, 0x01,             //   Usage Minimum (1)
    0x29, 0x05,             //   Usage Maximum (5)
    0x91, 0x02,             //   Output (Data,Var,Abs)
    0x95, 0x01,             //   Report Count (1)
    0x75, 0x03,             //   Report Size (3)
    0x91, 0x01,             //   Output (Const)   LED��������
    //--------- 6�������� ---------
    0x95, 0x06,             //   Report Count (6)
    0x75, 0x08,             //   Report Size (8)
    0x15, 0x00,             //   Logical Minimum (0)
    0x25, 0x65,             //   Logical Maximum (101)
    0x05, 0x07,             //   Usage Page (Keyboard/Keypad)
    0x19, 0x00,             //   Usage Minimum (0)
    0x29, 0x65,             //   Usage Maximum (101)
    0x81, 0x00,             //   Input (Data,Array)
    0xC0                    // End Collection
};

/* A1: Consumer Control TLC —— 2 字节小端 usage（0=释放） */
static const uint8_t ConsumerDescr[] = {
    0x05, 0x0C,             // Usage Page (Consumer)
    0x09, 0x01,             // Usage (Consumer Control)
    0xA1, 0x01,             // Collection (Application)
    0x15, 0x00,             // Logical Minimum (0)
    0x26, 0xFF, 0x03,       // Logical Maximum (0x03FF)
    0x19, 0x00,             // Usage Minimum (0)
    0x2A, 0xFF, 0x03,       // Usage Maximum (0x03FF)
    0x75, 0x10,             // Report Size (16)
    0x95, 0x01,             // Report Count (1)
    0x81, 0x00,             // Input (Data,Array)
    0xC0                    // End Collection
};

static const uint8_t RawHIDDescr[] = {
    0x06, 0x60, 0xFF, 0x09, 0x61, 0xA1, 0x01,
    0x09, 0x62, 0x15, 0x00, 0x26, 0xFF, 0x00, 0x95, 0x20, 0x75, 0x08, 0x81, 0x02,
    0x09, 0x63, 0x15, 0x00, 0x26, 0xFF, 0x00, 0x95, 0x20, 0x75, 0x08, 0x91, 0x02, 0xC0
};

static const uint8_t MyCfgDescr[] = {
    0x09,0x02,0x62,0x00,USB_INTERFACE_MAX_NUM,0x01,0x04,0xA0,0x23,
    0x09,0x04,0x00,0x00,0x02,0x03,0x01,0x01,0x00,                       //�ӿ�������(��=HID, ����=1�����豸, Э��=1����)
    0x09,0x21,0x11,0x01,0x00,0x01,0x22,                                 //HID��������
    (uint8_t)sizeof(HIDDescr),(uint8_t)(sizeof(HIDDescr) >> 8),         //��������������
    0x07,0x05,0x81,0x03,DevEP1SIZE,0x00,0x01,                           //�˵�������: �˵�1 IN (���̱����ϴ�)
    0x07,0x05,0x01,0x03,DevEP1SIZE,0x00,0x01,
    0x09,0x04,0x01,0x00,0x02,0x03,0x00,0x00,0x00,
    0x09,0x21,0x11,0x01,0x00,0x01,0x22,
    (uint8_t)sizeof(RawHIDDescr),(uint8_t)(sizeof(RawHIDDescr) >> 8),
    0x07,0x05,0x82,0x03,DevEP2SIZE,0x00,0x01,
    0x07,0x05,0x02,0x03,DevEP2SIZE,0x00,0x01,
    0x09,0x04,0x02,0x00,0x01,0x03,0x00,0x00,0x00,                       // 接口2: Consumer HID
    0x09,0x21,0x11,0x01,0x00,0x01,0x22,
    (uint8_t)sizeof(ConsumerDescr),(uint8_t)(sizeof(ConsumerDescr) >> 8),
    0x07,0x05,0x83,0x03,DevEP3SIZE,0x00,0x01                             // EP3 IN
};
// ����������
static const uint8_t MyLangDescr[] = {0x04, 0x03, 0x09, 0x04};
// ������Ϣ
static const uint8_t MyManuInfo[] = {0x0E, 0x03, 'w', 0, 'c', 0, 'h', 0, '.', 0, 'c', 0, 'n', 0};
// ��Ʒ��Ϣ
static const uint8_t MyProdInfo[] = {0x0C, 0x03, 'C', 0, 'H', 0, '5', 0, '8', 0, 'x', 0};

/**********************************************************/
static uint8_t        DevConfig, Ready = 0;
static volatile uint8_t host_attach = 0;   // �յ����߸�λ(bus reset)=���������룬���� USB/������ѡһ��
static uint8_t        SetupReqCode;
static uint16_t       SetupReqLen;
static const uint8_t *pDescr;
static uint8_t        Report_Value[USB_INTERFACE_MAX_INDEX+1] = {0x00};
static uint8_t        Idle_Value[USB_INTERFACE_MAX_INDEX+1] = {0x00};
static uint8_t        USB_SleepStatus = 0x00; /* USB˯��״̬ */

/******** �û��Զ������˵�RAM ****************************************/
__attribute__((aligned(4))) static uint8_t EP0_Databuf[64 + 64 + 64]; //ep0(64)+ep4_out(64)+ep4_in(64)
__attribute__((aligned(4))) static uint8_t EP1_Databuf[64 + 64];      //ep1_out(64)+ep1_in(64)
__attribute__((aligned(4))) static uint8_t EP2_Databuf[64 + 64];      //ep2_out(64)+ep2_in(64)
__attribute__((aligned(4))) static uint8_t EP3_Databuf[64 + 64];      //ep3_out(64)+ep3_in(64)

/*********************************************************************
 * @fn      UsbHid_Connected
 *
 * @brief   �����Ƿ��Ѿ�ö�ٺ�(�� UsbHid.h)
 *
 * @return  1-���Է�����, 0-����
 */
uint8_t UsbHid_Connected(void)
{
    return (uint8_t)(DevConfig && Ready);
}

/*********************************************************************
 * @fn      UsbHid_SendReport
 *
 * @brief   ���˵�1дһ�� 8 �ֽڼ��̱���(�� UsbHid.h)
 *
 * @return  1-��д��˵�, 0-�˵�æ��������û���ú�
 */
uint8_t UsbHid_SendReport(uint8_t *report)
{
    if(!UsbHid_Connected())
    {
        return 0;
    }
    if(EP1_GetINSta() == 0)         // ��һ�ε����ݻ�û������ȡ�ߣ���һ���ٷ�
    {
        return 0;
    }

    memcpy(pEP1_IN_DataBuf, report, KB_REPORT_SIZE);
    DevEP1_IN_Deal(KB_REPORT_SIZE); // д�뷢�ͳ��Ȳ���ACK���ȴ�������IN���ư�����ȡ��
    return 1;
}

uint8_t UsbHid_SendRawReport(const uint8_t *buf, uint8_t len)
{
    if(!UsbHid_Connected() || (EP2_GetINSta() == 0))
    {
        return 0;
    }
    if(len > DevEP2SIZE)
    {
        len = DevEP2SIZE;
    }
    memcpy(pEP2_IN_DataBuf, buf, len);
    DevEP2_IN_Deal(len);
    return 1;
}


/* A1: 通过 EP3 发一帧 Consumer Control 报表 */
uint8_t UsbHid_SendConsumerReport(uint16_t usage)
{
    if(!UsbHid_Connected() || (EP3_GetINSta() == 0))
    {
        return 0;
    }
    Consumer_BuildReport(usage, pEP3_IN_DataBuf);
    DevEP3_IN_Deal(KB_CONSUMER_REPORT_SIZE);
    return 1;
}

/*********************************************************************
 * @fn      UsbHid_Init
 *
 * @brief   USB �豸��ʼ�����ѷ��ͺ���ע��� Kbd.c(�� UsbHid.h)
 *
 * @return  1-USB ���������Ӳ�ö�����, 0-û�� USB ����
 */
uint8_t UsbHid_Init(void)
{
    uint16_t t = USB_ENUM_TIMEOUT_MS;               // ������ö�٣���� USB_ENUM_TIMEOUT_MS ms

    pEP0_RAM_Addr = EP0_Databuf;    //���û�����64�ֽڡ�
    pEP1_RAM_Addr = EP1_Databuf;
    pEP2_RAM_Addr = EP2_Databuf;
    pEP3_RAM_Addr = EP3_Databuf;

    USB_DeviceInit();
    PFIC_EnableIRQ(USB_IRQn);

    // �����ڵĻ����ȷ����߸�λ(bus reset���� host_attach �� 1)������·� SET_CONFIGURATION��
    // û������ / ֻ����ͷ�Ͳ��������߸�λ��host_attach һֱ�� 0����ǰ�˳��õ��÷���������
    while(t)
    {
        if(host_attach || Ready)
        {
            break;
        }
        mDelaymS(1);
        t--;
    }

    if(!Ready)
    {
        // USB_ENUM_TIMEOUT_MS ms ��ûö���ꡣ�����������
        //   1) �����ڡ�ֻ�ǻ�û���(���Ըտ����������ߴ��ڹ���)�����ǲ��ŵģ�
        //      ������ USB��������е��������� D+ �����������ţ����߶��ò��ˡ�
        //   2) ����û���� / ֻ���˸����ͷ���ŵ� USB����������
        if(host_attach)
        {
            KB_SetSendFunc(UsbHid_SendReport);
    KB_SetConsumerSendFunc(UsbHid_SendConsumerReport);
            Vial_SetSendFunc(UsbHid_SendRawReport);
            PRINT("usb: host attached, not configured yet\n");
            return 1;
        }
        return 0;
    }

    KB_SetSendFunc(UsbHid_SendReport);
    KB_SetConsumerSendFunc(UsbHid_SendConsumerReport);
    Vial_SetSendFunc(UsbHid_SendRawReport);
    PRINT("usb: host configured\n");
    return 1;
}

/*********************************************************************
 * @fn      UsbHid_Exit
 *
 * @brief   �ص� USB �豸�ڲ��ͷ� D+ ��������(�� UsbHid.h)
 *
 * @return  none
 */
void UsbHid_Exit(void)
{
    PFIC_DisableIRQ(USB_IRQn);

    R8_USB_CTRL = 0x00;                                 // �ص� USB �豸����
    R8_UDEV_CTRL = 0x00;                                // �ص� USB �˿�
    R16_PIN_ANALOG_IE &= ~(RB_PIN_USB_IE | RB_PIN_USB_DP_PU);   // �ͷ� D+ ����
    R8_USB_DEV_AD = 0x00;

    KB_SetSendFunc(NULL);
    KB_SetConsumerSendFunc(NULL);                               // ������ USB ��������
    Vial_SetSendFunc(NULL);
}

/*********************************************************************
 * @fn      USB_DevTransProcess
 *
 * @brief   USB ���䴦������
 *
 * @return  none
 */
void USB_DevTransProcess(void)  //USB�豸�����жϴ���
{
    uint8_t len, chtype;        //len���ڿ���������chtype���ڴ�����ݴ��䷽����������͡����յĶ������Ϣ
    uint8_t intflag, errflag = 0;   //intflag���ڴ�ű�־�Ĵ���ֵ��errflag���ڱ���Ƿ�֧��������ָ��

    intflag = R8_USB_INT_FG;        //ȡ���жϱ�ʶ�Ĵ�����ֵ

    if(intflag & RB_UIF_TRANSFER)   //�ж�_INT_FG�е�USB��������жϱ�־λ�����д�������ж��ˣ���if���
    {
        if((R8_USB_INT_ST & MASK_UIS_TOKEN) != MASK_UIS_TOKEN) // �ǿ���   //�ж��ж�״̬�Ĵ����е�5:4λ���鿴���Ƶ�PID��ʶ��������λ����11����ʾ���У�����if���
        {
            switch(R8_USB_INT_ST & (MASK_UIS_TOKEN | MASK_UIS_ENDP))    //ȡ�����Ƶ�PID��ʶ���豸ģʽ�µ�3:0λ�Ķ˵�š�����ģʽ��3:0λ��Ӧ��PID��ʶλ
            // �����������ƺͶ˵��
            {
                case UIS_TOKEN_IN:      //���ư���PIDΪIN��5:4λΪ10��3:0λ�Ķ˵��Ϊ0��IN���ƣ��豸�����������ݡ�_UIS_��USB�ж�״̬
                {                       //�˵�0Ϊ˫��˵㣬�������ƴ��䡣 ��|0������ʡ����
                    switch(SetupReqCode)//���ֵ�����յ�SETUP��ʱ��ֵ���ں������SETUP���������򣬶�Ӧ���ƴ�������ý׶Ρ�
                    {
                        case USB_GET_DESCRIPTOR:    //USB��׼���������USB�豸��ȡ����
                            len = SetupReqLen >= DevEP0SIZE ? DevEP0SIZE : SetupReqLen; // ���ΰ����䳤�ȡ��Ϊ64�ֽڣ�����64�ֽڷֶ�δ�����ǰ����Ҫ������
                            memcpy(pEP0_DataBuf, pDescr, len);//memcpy:�ڴ濽����������(����λ)��ַ����(����λ)�ַ������ȵ�(һ��λ)��ַ��
                            //DMAֱ�����ڴ����������⵽�ڴ�ĸ�д�������õ�Ƭ�����ƾͿ��Խ��ڴ��е����ݷ��ͳ�ȥ�����ֻ���������黥�ำֵ�����漰��DMAƥ��������ڴ棬���޷�����DMA��
                            SetupReqLen -= len;     //��¼ʣ�µ���Ҫ���͵����ݳ���
                            pDescr += len;          //���½�������Ҫ���͵����ݵ���ʼ��ַ,����������
                            R8_UEP0_T_LEN = len;    //�˵�0���ͳ��ȼĴ�����д�뱾�ΰ����䳤��
                            R8_UEP0_CTRL ^= RB_UEP_T_TOG;   // ͬ���л���IN���򣨶��ڵ�Ƭ������T���򣩵�PID�е�DATA0��DATA1�л�
                            break;                  //��ֵ��˵���ƼĴ��������ְ���Ӧ��ACK��NAK��STALL������Ӳ������ɷ��Ϲ淶�İ���DMA�Զ�����
                        case USB_SET_ADDRESS:       //USB��׼�������Ϊ�豸����һ��Ψһ��ַ����Χ0��127��0ΪĬ�ϵ�ַ
                            R8_USB_DEV_AD = (R8_USB_DEV_AD & RB_UDA_GP_BIT) | SetupReqLen;
                                    //7λ��ַ+���λ���û��Զ����ַ��Ĭ��Ϊ1�������ϡ������䳤�ȡ�������ġ������䳤�ȡ��ں��渳ֵ���˵�ַλ��
                            R8_UEP0_CTRL = UEP_R_RES_ACK | UEP_T_RES_NAK;
                                    //R��ӦOUT����ACK��T��ӦIN����NAK�����CASE��֧����IN���򣬵�DMA��Ӧ�ڴ��У���Ƭ��û�����ݸ���ʱ����NAK���ְ���
                            break;                                                  //һ��������OUT�����豸��ذ�������������ӦNAK��

                        case USB_SET_FEATURE:       //USB��׼�������Ҫ������һ�����豸���ӿڻ�˵��ϵ�����
                            break;

                        default:
                            R8_UEP0_T_LEN = 0;      //״̬�׶�����жϻ�����ǿ���ϴ�0�������ݰ��������ƴ��䣨�����ֶγ���Ϊ0�����ݰ�������SYNC��PID��EOP�ֶζ��У�
                            R8_UEP0_CTRL = UEP_R_RES_ACK | UEP_T_RES_NAK;
                                    //R��ӦOUT����ACK��T��ӦIN����NAK�����CASE��֧����OUT���򣬵�DMA��Ӧ�ڴ��и����������ҵ�Ƭ����������ʱ����ACK���ְ���
                            break;
                    }
                }
                break;

                case UIS_TOKEN_OUT:     //���ư���PIDΪOUT��5:4λΪ00��3:0λ�Ķ˵��Ϊ0��OUT���ƣ��������豸�����ݡ�
                {                       //�˵�0Ϊ˫��˵㣬�������ƴ��䡣 ��|0������ʡ����
                    len = R8_USB_RX_LEN;    //��ȡ��ǰUSB���ճ��ȼĴ����д洢�Ľ��յ������ֽ��� //���ճ��ȼĴ���Ϊ�����˵㹲�ã����ͳ��ȼĴ������и���
                    if((SetupReqCode == DEF_USB_SET_REPORT) && (len >= 1))
                    {   // ����ͨ�����ƹܵ��·���LED�������
                        KB_SetLEDState(pEP0_DataBuf[len - 1]);
                    }
                }
                break;

                case UIS_TOKEN_OUT | 1: //���ư���PIDΪOUT���˵��Ϊ1
                {
                    if(R8_USB_INT_ST & RB_UIS_TOG_OK)   //Ӳ�����ж��Ƿ���ȷ��ͬ���л����ݰ���ͬ���л���ȷ����һλ�Զ���λ
                    { // ��ͬ�������ݰ�������
                        R8_UEP1_CTRL ^= RB_UEP_R_TOG;   //OUT�����DATAͬ���л����趨һ������ֵ��
                        len = R8_USB_RX_LEN;        //��ȡ�������ݵ��ֽ���
                        DevEP1_OUT_Deal(len);       //���ͳ���Ϊlen���ֽڣ��Զ���ACK���ְ����Զ���ĳ���
                    }
                }
                break;

                case UIS_TOKEN_IN | 1: //���ư���PIDΪIN���˵��Ϊ1
                    R8_UEP1_CTRL ^= RB_UEP_T_TOG;       //IN�����DATA�л�һ�¡��趨��Ҫ���͵İ���PID��
                    R8_UEP1_CTRL = (R8_UEP1_CTRL & ~MASK_UEP_T_RES) | UEP_T_RES_NAK;    //��DMA��û���ɵ�Ƭ����������ʱ����T��ӦIN������ΪNAK�������˾ͷ������ݡ�
                    break;

                case UIS_TOKEN_OUT | 2:
                    if(R8_USB_INT_ST & RB_UIS_TOG_OK)
                    {
                        R8_UEP2_CTRL ^= RB_UEP_R_TOG;
                        DevEP2_OUT_Deal(R8_USB_RX_LEN);
                    }
                    break;

                case UIS_TOKEN_IN | 2:
                    R8_UEP2_CTRL ^= RB_UEP_T_TOG;
                    R8_UEP2_CTRL = (R8_UEP2_CTRL & ~MASK_UEP_T_RES) | UEP_T_RES_NAK;
                    break;

                case UIS_TOKEN_IN | 3:
                    R8_UEP3_CTRL ^= RB_UEP_T_TOG;
                    R8_UEP3_CTRL = (R8_UEP3_CTRL & ~MASK_UEP_T_RES) | UEP_T_RES_NAK;
                    break;
            }
            R8_USB_INT_FG = RB_UIF_TRANSFER;    //д1�����жϱ�־
        }

        if(R8_USB_INT_ST & RB_UIS_SETUP_ACT) // Setup������
        {
            R8_UEP0_CTRL = RB_UEP_R_TOG | RB_UEP_T_TOG | UEP_R_RES_ACK | UEP_T_RES_NAK;
                        //R��ӦOUT�����ڴ�ΪDATA1��DMA�յ������ݰ���PIDҪΪDATA1�����������ݴ���Ҫ�ش�����ACK��DMA��Ӧ�ڴ����յ������ݣ���Ƭ������������
                        //T��ӦIN�����趨ΪDATA1����Ƭ������������DMA��Ӧ�ڴ棬��DATA1���ͳ�ȥ����NAK����Ƭ��û��׼�������ݣ���
            SetupReqLen = pSetupReqPak->wLength;    //���ݽ׶ε��ֽ���      //pSetupReqPak�����˵�0��RAM��ַǿ��ת����һ����Žṹ��ĵ�ַ���ṹ���Ա���ν�������
            SetupReqCode = pSetupReqPak->bRequest;  //��������
            chtype = pSetupReqPak->bRequestType;    //�������ݴ��䷽����������͡����յĶ������Ϣ

            len = 0;
            errflag = 0;
            if((pSetupReqPak->bRequestType & USB_REQ_TYP_MASK) != USB_REQ_TYP_STANDARD) //�ж���������ͣ�������Ǳ�׼���󣬽�if���
            {
                /* �Ǳ�׼���� */
                /* ��������,�������󣬲�������� */
                if(pSetupReqPak->bRequestType & 0x40)   //ȡ�������е�ĳһλ���ж��Ƿ�Ϊ0����Ϊ���if���
                {
                    /* �������� */
                }
                else if(pSetupReqPak->bRequestType & 0x20)  //ȡ�������е�ĳһλ���ж��Ƿ�Ϊ0����Ϊ���if���
                {   //�ж�ΪHID������
                    switch(SetupReqCode)    //�ж���������
                    {
                        case DEF_USB_SET_IDLE: /* 0x0A: SET_IDLE */         //����������HID�豸�ض����뱨���Ŀ���ʱ����
                            Idle_Value[pSetupReqPak->wIndex] = (uint8_t)(pSetupReqPak->wValue>>8);
                            break; //���һ��Ҫ��

                        case DEF_USB_SET_REPORT: /* 0x09: SET_REPORT */     //����������HID�豸�ı���������
                            break;  // ���ݽ׶��ڶ˵�0��OUT�ж�(DEF_USB_SET_REPORT)��ȡ��

                        case DEF_USB_SET_PROTOCOL: /* 0x0B: SET_PROTOCOL */ //����������HID�豸��ǰ��ʹ�õ�Э��
                            Report_Value[pSetupReqPak->wIndex] = (uint8_t)(pSetupReqPak->wValue);
                            break;

                        case DEF_USB_GET_IDLE: /* 0x02: GET_IDLE */         //�������ȡHID�豸�ض����뱨���ĵ�ǰ�Ŀ��б���
                            EP0_Databuf[0] = Idle_Value[pSetupReqPak->wIndex];
                            len = 1;
                            break;

                        case DEF_USB_GET_PROTOCOL: /* 0x03: GET_PROTOCOL */     //��������HID�豸��ǰ��ʹ�õ�Э��
                            EP0_Databuf[0] = Report_Value[pSetupReqPak->wIndex];
                            len = 1;
                            break;

                        default:
                            errflag = 0xFF;
                    }
                }
            }
            else    //�ж�Ϊ��׼����
            {
                switch(SetupReqCode)    //�ж���������
                {
                    case USB_GET_DESCRIPTOR:    //�������ñ�׼������
                    {
                        switch(((pSetupReqPak->wValue) >> 8))   //����8λ����ԭ���ĸ�8λ�Ƿ�Ϊ0��Ϊ1��ʾ����ΪIN�������s-case���
                        {
                            case USB_DESCR_TYP_DEVICE:  //��ͬ��ֵ������ͬ��������������豸������
                            {
                                pDescr = MyDevDescr;    //���豸�������ַ�������pDescr��ַ�У�����ñ�׼�����������caseĩβ���ÿ�����������
                                len = MyDevDescr[0];    //Э��涨�豸�����������ֽڴ���ֽ������ȡ������������õ�len����
                            }
                            break;

                            case USB_DESCR_TYP_CONFIG:  //������������������
                            {
                                pDescr = MyCfgDescr;    //�������������ַ�������pDescr��ַ�У�֮��ᷢ��
                                len = MyCfgDescr[2];    //Э��涨�����������ĵ������ֽڴ��������Ϣ���ܳ�
                            }
                            break;

                            case USB_DESCR_TYP_HID:     //���������˻��ӿ������������˴��ṹ���е�wIndex��������������ͬ����Ϊ�ӿںš�
                                switch((pSetupReqPak->wIndex) & 0xff)       //ȡ�Ͱ�λ���߰�λĨȥ
                                {
                                    /* ѡ��ӿ� */
                                    case 0:
                                        pDescr = (uint8_t *)(&MyCfgDescr[18]);  //���ӿڵ������������λ�ã�������
                                        len = 9;
                                        break;

                                    case 1:
                                        pDescr = (uint8_t *)(&MyCfgDescr[50]);
                                        len = 9;
                                        break;

                                    default:
                                        /* ��֧�ֵ��ַ��������� */
                                        errflag = 0xff;
                                        break;
                                }
                                break;

                            case USB_DESCR_TYP_REPORT:  //���������豸����������
                            {
                                if(((pSetupReqPak->wIndex) & 0xff) == 0) //�ӿ�0����������
                                {
                                    pDescr = HIDDescr; //����׼���ϴ�
                                    len = sizeof(HIDDescr);
                                }
                                else if(((pSetupReqPak->wIndex) & 0xff) == 1)
                                {
                                    pDescr = RawHIDDescr;
                                    len = sizeof(RawHIDDescr);
                                }
                                else if(((pSetupReqPak->wIndex) & 0xff) == 2)
                                {
                                    pDescr = ConsumerDescr;
                                    len = sizeof(ConsumerDescr);
                                }
                                else
                                    len = 0xff;
                            }
                            break;

                            case USB_DESCR_TYP_STRING:  //���������豸�ַ���������
                            {
                                switch((pSetupReqPak->wValue) & 0xff)   //����wValue��ֵ�����ַ�����Ϣ
                                {
                                    case 1:
                                        pDescr = MyManuInfo;
                                        len = MyManuInfo[0];
                                        break;
                                    case 2:
                                        pDescr = MyProdInfo;
                                        len = MyProdInfo[0];
                                        break;
                                    case 0:
                                        pDescr = MyLangDescr;
                                        len = MyLangDescr[0];
                                        break;
                                    default:
                                        errflag = 0xFF; // ��֧�ֵ��ַ���������
                                        break;
                                }
                            }
                            break;

                            default:
                                errflag = 0xff;
                                break;
                        }
                        if(SetupReqLen > len)
                            SetupReqLen = len;      //ʵ�����ϴ��ܳ���
                        len = (SetupReqLen >= DevEP0SIZE) ? DevEP0SIZE : SetupReqLen;   //��󳤶�Ϊ64�ֽ�
                        memcpy(pEP0_DataBuf, pDescr, len);  //��������
                        pDescr += len;
                    }
                    break;

                    case USB_SET_ADDRESS:       //�����������豸��ַ
                        SetupReqLen = (pSetupReqPak->wValue) & 0xff;    //�������ַ���λ�豸��ַ�ݴ���SetupReqLen��
                        break;                                          //���ƽ׶λḳֵ���豸��ַ����

                    case USB_GET_CONFIGURATION: //���������豸��ǰ����
                        pEP0_DataBuf[0] = DevConfig;    //���豸���÷Ž�RAM
                        if(SetupReqLen > 1)
                            SetupReqLen = 1;    //�����ݽ׶ε��ֽ�����1����ΪDevConfigֻ��һ���ֽ�
                        break;

                    case USB_SET_CONFIGURATION: //�����������豸��ǰ����
                        DevConfig = (pSetupReqPak->wValue) & 0xff;  //ȡ�Ͱ�λ���߰�λĨȥ
                        Ready = 1;              //USB��������ɣ�����������ȡ���̱�����
                        break;

                    case USB_CLEAR_FEATURE:     //�ر�USB�豸������/���ܡ��������豸���Ƕ˵�����ϵġ�
                    {
                        if((pSetupReqPak->bRequestType & USB_REQ_RECIP_MASK) == USB_REQ_RECIP_ENDP) //�ж��ǲ��Ƕ˵�����������˵�ֹͣ������״̬��
                        {
                            switch((pSetupReqPak->wIndex) & 0xff)   //ȡ�Ͱ�λ���߰�λĨȥ���ж�����
                            {       //16λ�����λ�ж����ݴ��䷽��0ΪOUT��1ΪIN����λΪ�˵�š�
                                case 0x81:      //����_TOG��_T_RES����λ����������д��_NAK����ӦIN����NAK��ʾ�����ݷ���
                                    R8_UEP1_CTRL = (R8_UEP1_CTRL & ~(RB_UEP_T_TOG | MASK_UEP_T_RES)) | UEP_T_RES_NAK;
                                    break;
                                case 0x01:      //����_TOG��_R_RES����λ����������д��_ACK����ӦOUT����ACK��ʾ��������
                                    R8_UEP1_CTRL = (R8_UEP1_CTRL & ~(RB_UEP_R_TOG | MASK_UEP_R_RES)) | UEP_R_RES_ACK;
                                    break;
                                case 0x82:
                                    R8_UEP2_CTRL = (R8_UEP2_CTRL & ~(RB_UEP_T_TOG | MASK_UEP_T_RES)) | UEP_T_RES_NAK;
                                    break;
                                case 0x02:
                                    R8_UEP2_CTRL = (R8_UEP2_CTRL & ~(RB_UEP_R_TOG | MASK_UEP_R_RES)) | UEP_R_RES_ACK;
                                    break;
                                default:
                                    errflag = 0xFF; // ��֧�ֵĶ˵�
                                    break;
                            }
                        }
                        else if((pSetupReqPak->bRequestType & USB_REQ_RECIP_MASK) == USB_REQ_RECIP_DEVICE)  //�ж��ǲ����豸�����������豸���ѣ�
                        {
                            if(pSetupReqPak->wValue == 1)   //���ѱ�־λΪ1
                            {
                                USB_SleepStatus &= ~0x01;   //���λ����
                            }
                        }
                        else
                        {
                            errflag = 0xFF;
                        }
                    }
                    break;

                    case USB_SET_FEATURE:       //����USB�豸������/���ܡ��������豸���Ƕ˵�����ϵġ�
                        if((pSetupReqPak->bRequestType & USB_REQ_RECIP_MASK) == USB_REQ_RECIP_ENDP) //�ж��ǲ��Ƕ˵�������ʹ�˵�ֹͣ������
                        {
                            /* �˵� */
                            switch(pSetupReqPak->wIndex)    //�ж�����
                            {       //16λ�����λ�ж����ݴ��䷽��0ΪOUT��1ΪIN����λΪ�˵�š�
                                case 0x81:      //����_TOG��_T_RES��λ����������д��_STALL����������ָ��ֹͣ�˵�Ĺ���
                                    R8_UEP1_CTRL = (R8_UEP1_CTRL & ~(RB_UEP_T_TOG | MASK_UEP_T_RES)) | UEP_T_RES_STALL;
                                    break;
                                case 0x01:      //����_TOG��_R_RES��λ����������д��_STALL����������ָ��ֹͣ�˵�Ĺ���
                                    R8_UEP1_CTRL = (R8_UEP1_CTRL & ~(RB_UEP_R_TOG | MASK_UEP_R_RES)) | UEP_R_RES_STALL;
                                    break;
                                case 0x82:
                                    R8_UEP2_CTRL = (R8_UEP2_CTRL & ~(RB_UEP_T_TOG | MASK_UEP_T_RES)) | UEP_T_RES_STALL;
                                    break;
                                case 0x02:
                                    R8_UEP2_CTRL = (R8_UEP2_CTRL & ~(RB_UEP_R_TOG | MASK_UEP_R_RES)) | UEP_R_RES_STALL;
                                    break;
                                default:
                                    /* ��֧�ֵĶ˵� */
                                    errflag = 0xFF; // ��֧�ֵĶ˵�
                                    break;
                            }
                        }
                        else if((pSetupReqPak->bRequestType & USB_REQ_RECIP_MASK) == USB_REQ_RECIP_DEVICE)  //�ж��ǲ����豸������ʹ�豸���ߣ�
                        {
                            if(pSetupReqPak->wValue == 1)
                            {
                                USB_SleepStatus |= 0x01;    //����˯��
                            }
                        }
                        else
                        {
                            errflag = 0xFF;
                        }
                        break;

                    case USB_GET_INTERFACE:     //�������ýӿڵ�ǰ������ѡ������ֵ
                        pEP0_DataBuf[0] = 0x00;
                        if(SetupReqLen > 1)
                            SetupReqLen = 1;    //�����ݽ׶ε��ֽ�����1����Ϊ��������ֻ��һ���ֽ�
                        break;

                    case USB_SET_INTERFACE:     //�����뼤���豸��ĳ���ӿ�
                        break;

                    case USB_GET_STATUS:        //���������豸���ӿڻ��Ƕ˵��״̬
                        if((pSetupReqPak->bRequestType & USB_REQ_RECIP_MASK) == USB_REQ_RECIP_ENDP) //�ж��Ƿ�Ϊ�˵�״̬
                        {
                            /* �˵� */
                            pEP0_DataBuf[0] = 0x00;
                            switch(pSetupReqPak->wIndex)
                            {       //16λ�����λ�ж����ݴ��䷽��0ΪOUT��1ΪIN����λΪ�˵�š�
                                case 0x81:      //�ж�_TOG��_T_RES��λ��������STALL״̬����if���
                                    if((R8_UEP1_CTRL & (RB_UEP_T_TOG | MASK_UEP_T_RES)) == UEP_T_RES_STALL)
                                    {
                                        pEP0_DataBuf[0] = 0x01; //����D0Ϊ1����ʾ�˵㱻ֹͣ�����ˡ���λ��SET_FEATURE��CLEAR_FEATURE�������á�
                                    }
                                    break;

                                case 0x01:      //�ж�_TOG��_R_RES��λ��������STALL״̬����if���
                                    if((R8_UEP1_CTRL & (RB_UEP_R_TOG | MASK_UEP_R_RES)) == UEP_R_RES_STALL)
                                    {
                                        pEP0_DataBuf[0] = 0x01;
                                    }
                                    break;
                                case 0x82:
                                    if((R8_UEP2_CTRL & (RB_UEP_T_TOG | MASK_UEP_T_RES)) == UEP_T_RES_STALL)
                                    {
                                        pEP0_DataBuf[0] = 0x01;
                                    }
                                    break;
                                case 0x02:
                                    if((R8_UEP2_CTRL & (RB_UEP_R_TOG | MASK_UEP_R_RES)) == UEP_R_RES_STALL)
                                    {
                                        pEP0_DataBuf[0] = 0x01;
                                    }
                                    break;
                            }
                        }
                        else if((pSetupReqPak->bRequestType & USB_REQ_RECIP_MASK) == USB_REQ_RECIP_DEVICE)  //�ж��Ƿ�Ϊ�豸״̬
                        {
                            pEP0_DataBuf[0] = 0x00;
                            if(USB_SleepStatus)     //����豸����˯��״̬
                            {
                                pEP0_DataBuf[0] = 0x02;     //���λD0Ϊ0����ʾ�豸�����߹��磬Ϊ1��ʾ�豸�Թ��硣 D1λΪ1��ʾ֧��Զ�̻��ѣ�Ϊ0��ʾ��֧�֡�
                            }
                            else
                            {
                                pEP0_DataBuf[0] = 0x00;
                            }
                        }
                        pEP0_DataBuf[1] = 0;    //����״̬��Ϣ�ĸ�ʽΪ16λ�����߰�λ����Ϊ0
                        if(SetupReqLen >= 2)
                        {
                            SetupReqLen = 2;    //�����ݽ׶ε��ֽ�����2����Ϊ��������ֻ��2���ֽ�
                        }
                        break;

                    default:
                        errflag = 0xff;
                        break;
                }
            }
            if(errflag == 0xff) // �����֧��
            {
                R8_UEP0_CTRL = RB_UEP_R_TOG | RB_UEP_T_TOG | UEP_R_RES_STALL | UEP_T_RES_STALL; // STALL
            }
            else
            {
                if(chtype & 0x80)   // �ϴ������λΪ1�����ݴ��䷽��Ϊ�豸���������䡣
                {
                    len = (SetupReqLen > DevEP0SIZE) ? DevEP0SIZE : SetupReqLen;
                    SetupReqLen -= len;
                }
                else
                    len = 0;        // �´������λΪ0�����ݴ��䷽��Ϊ�������豸���䡣
                R8_UEP0_T_LEN = len;
                R8_UEP0_CTRL = RB_UEP_R_TOG | RB_UEP_T_TOG | UEP_R_RES_ACK | UEP_T_RES_ACK;     // Ĭ�����ݰ���DATA1
            }

            R8_USB_INT_FG = RB_UIF_TRANSFER;    //д1���жϱ�ʶ
        }
    }


    else if(intflag & RB_UIF_BUS_RST)   //�ж�_INT_FG�е����߸�λ��־λ��Ϊ1����
    {
        host_attach = 1;                 // �յ����߸�λ=��������������(deviceģʽö�ٵ�һ��)
        R8_USB_DEV_AD = 0;      //�豸��ַд��0�����������·�����豸һ���µ�ַ
        R8_UEP0_CTRL = UEP_R_RES_ACK | UEP_T_RES_NAK;   //�Ѷ˵�0�Ŀ��ƼĴ�����д�ɣ�������Ӧ��ӦACK��ʾ�����յ���������ӦNAK��ʾû������Ҫ����
        R8_UEP1_CTRL = UEP_R_RES_ACK | UEP_T_RES_NAK;
        R8_UEP2_CTRL = UEP_R_RES_ACK | UEP_T_RES_NAK;
        R8_UEP3_CTRL = UEP_R_RES_ACK | UEP_T_RES_NAK;
        DevConfig = 0;                          //��������ö�٣��ȴ�SET_CONFIGURATION
        Ready = 0;
        R8_USB_INT_FG = RB_UIF_BUS_RST; //д1���жϱ�ʶ
    }
    else if(intflag & RB_UIF_SUSPEND)   //�ж�_INT_FG�е����߹�������¼��жϱ�־λ������ͻ��Ѷ��ᴥ�����ж�
    {
        if(R8_USB_MIS_ST & RB_UMS_SUSPEND)  //ȡ������״̬�Ĵ����еĹ���״̬λ��Ϊ1��ʾUSB���ߴ��ڹ���̬��Ϊ0��ʾ���ߴ��ڷǹ���̬
        {
            Ready = 0;
            PRINT("Ready_Sleep = %d\n",Ready);
        } // ����     //���豸���ڿ���״̬����3ms��������Ҫ���豸���������ڵ������ߣ�
        else    //��������жϱ���������û�б��ж�Ϊ����
        {
            Ready = 1;
            PRINT("Ready_WeakUp = %d\n",Ready);
        } // ����
        R8_USB_INT_FG = RB_UIF_SUSPEND; //д1���жϱ�־
    }
    else
    {
        R8_USB_INT_FG = intflag;    //_INT_FG��û���жϱ�ʶ���ٰ�ԭֵд��ԭ���ļĴ���
    }
}

/*********************************************************************
 * @fn      DevWakeup
 *
 * @brief   �豸ģʽ��������
 *
 * @return  none
 */
void DevWakeup(void)
{
    R16_PIN_ANALOG_IE &= ~(RB_PIN_USB_DP_PU);
    R8_UDEV_CTRL |= RB_UD_LOW_SPEED;
    mDelaymS(2);
    R8_UDEV_CTRL &= ~RB_UD_LOW_SPEED;
    R16_PIN_ANALOG_IE |= RB_PIN_USB_DP_PU;
}

/*********************************************************************
 * @fn      DevEP1_OUT_Deal
 *
 * @brief   �˵�1�´����ݴ����������·���LED�������(ָʾ��״̬)
 *
 * @param   l   - ���������ݳ���
 *
 * @return  none
 */
void DevEP1_OUT_Deal(uint8_t l)
{ /* �û����Զ��� */
    if(l >= 1)
    {
        KB_SetLEDState(pEP1_OUT_DataBuf[0]);
        PRINT("LED = 0x%02x\n", KB_LED_State);
    }
}

void DevEP2_OUT_Deal(uint8_t l)
{
    Vial_RawHidReceive(pEP2_OUT_DataBuf, l);
}

/*********************************************************************
 * @fn      USB_IRQHandler
 *
 * @brief   USB �жϷ�����򣺰��ж�ת�� USB_DevTransProcess ������
 *          ʹ�� WCH-Interrupt-fast(�Ĵ�����1)������ .highcode �Σ��� 1.2 ��һ�¡�
 *          ȱ�������ʱ�жϻ��䵽�����ļ��� weak ռλ�����ϣ�USB ��ȫ�޷�ö�١�
 *
 * @return  none
 */
__attribute__((interrupt("WCH-Interrupt-fast")))
__attribute__((section(".highcode")))
void USB_IRQHandler(void) /* USB �жϷ������,ʹ�üĴ�����1 */
{
    USB_DevTransProcess();
}
/******************************** endfile @ UsbHid *****************************/
