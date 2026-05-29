#include "message.h"
#include "serial.h"
#include "led.h"
#include "crc.h"
#include "flash.h"
#include "bootloader.h"  
#include "string.h"  
#include "stdio.h"

#pragma pack(1)
typedef struct
{
    uint8_t length;
    uint8_t packid;
    uint8_t data[120];
    uint8_t crch;
    uint8_t crcl;
} FRAME_UPDATE;
#pragma pack()

typedef enum
{
    RECV_FRAME_INFO = 0,
    RECV_FRAME_DATA,
} UPDATESTEP_T;

FIRMWAREINFO_t frame_info = {0};

static uint8_t CtrlLed(uint16_t length, uint8_t *data);
static void CtrlPWM(uint16_t length, uint8_t *data);
static void DealUpdate(uint16_t length, uint8_t *data, uint32_t tick);


#define GUN_MAX_NUM 3  // 0=全部，1=枪1，2=枪2
static uint8_t last_r[GUN_MAX_NUM]    = {0xFF, 0xFF, 0xFF};
static uint8_t last_g[GUN_MAX_NUM]    = {0xFF, 0xFF, 0xFF};
static uint8_t last_b[GUN_MAX_NUM]    = {0xFF, 0xFF, 0xFF};
static uint8_t last_mode[GUN_MAX_NUM] = {0xFF, 0xFF, 0xFF};
static uint8_t last_freq[GUN_MAX_NUM] = {0xFF, 0xFF, 0xFF};
static uint8_t last_soc[GUN_MAX_NUM]  = {0xFF, 0xFF, 0xFF};

static uint32_t onlineTick = 0;
/**********消息解析主入口********/
uint8_t DealMessage(uint32_t tick)
{
    uint8_t recvData[128];
    static uint8_t ret = 0;
    uint16_t recvLen = Serial_Read(recvData);      // 从RS485读数据

    // 最小长度校验：协议最小9字节，不足直接丢弃
    if (recvLen < 9)
        return 0;

    //帧头校验：固定 0x0F 0x00
    if (recvData[0] != 0x0F || recvData[1] != 0x00)
        return 0;

    // 地址校验：固定 0x01（本机地址）
    if (recvData[2] != 0x01)
        return 0;

		// 校验通过：更新在线时间 + 处理LED指令
    onlineTick = tick;
    ret = CtrlLed(recvLen, recvData);
    return ret;
}

/*********协议回复函数*************/
//帧头(0F 00) + 地址(01) + 命令 + 数据长度(2B) + 数据 + CRC(2B) + 帧尾(16)
static void SendReply(uint8_t cmd, uint8_t gunid,uint8_t status, const uint8_t *ver)
{
    uint8_t buf[32] = {0};
    uint16_t crc;
    uint8_t len = 0;

    buf[len++] = 0x0F;
    buf[len++] = 0x00;
    buf[len++] = 0x01;
    buf[len++] = cmd;

    if (cmd == 0x01)  // 命令0x01：LED控制回复 → 回复枪号+状态
    {
        buf[len++] = 0x00;
        buf[len++] = 0x02;
		   	buf[len++] = gunid;
        buf[len++] = status;
    }
		
    else if (cmd == 0x02)   // 命令0x02：版本查询回复 → 回复3字节版本号
    {
        buf[len++] = 0x00;
        buf[len++] = 0x03;
        buf[len++] = ver[0];
        buf[len++] = ver[1];
        buf[len++] = ver[2];
    }
    else
    {
        return;
    }

		 // CRC校验 + 帧尾0x16
    crc = CRC16(buf, len);
    buf[len++] = (crc >> 8) & 0xFF; 
    buf[len++] = crc & 0xFF;        
    buf[len++] = 0x16;

    Serial_Send(buf, len);// 串口发送回复
}

/*****解析上位机指令，控制枪的 RGB 灯效***************/
/*****解析上位机指令，控制新版 WS2812B 灯效***************/
uint8_t LED_mode = 0;
uint8_t Cur_LED_mode = 0;
uint8_t Last_LED_mode = 0;

static uint8_t CtrlLed(uint16_t length, uint8_t *data)
{
    uint8_t cmd = data[3];                        // 命令码
    uint16_t data_len = (data[4] << 8) | data[5]; // 数据长度
    uint16_t calc_crc, recv_crc;
    uint8_t crc_h, crc_l;

    /*
     * 不能一开始就写 gunid = data[9]。
     * 因为查询版本命令 0x02 的 data_len = 0，此时 data[9] 不是有效数据。
     */
    uint8_t gunid = 0;

    /*
     * 总长度 = 帧头2 + 地址1 + 命令1 + 长度2 + 数据N + CRC2 + 帧尾1
     *        = 9 + data_len
     */
    uint16_t total_len = 9 + data_len;

    // 长度检测
    if (length != total_len)
    {
        SendReply(cmd, gunid, 0x01, NULL);
        return 0;
    }

    // 帧尾检测，原版缺少这个检查
    if (data[length - 1] != 0x16)
    {
        SendReply(cmd, gunid, 0x01, NULL);
        return 0;
    }

    // CRC 校验：不包含 CRC_H、CRC_L 和帧尾 0x16
    crc_h = data[length - 3];
    crc_l = data[length - 2];
    recv_crc = (crc_h << 8) | crc_l;
    calc_crc = CRC16(data, length - 3);

    if (calc_crc != recv_crc)
    {
        SendReply(cmd, gunid, 0x01, NULL);
        return 0;
    }

    // ==================== 命令0x01：设置LED灯效 ====================
    if (cmd == 0x01 && data_len == 7)
    {
        uint8_t R = data[6];       // 红色亮度 0~255
        uint8_t G = data[7];       // 绿色亮度 0~255
        uint8_t B = data[8];       // 蓝色亮度 0~255
        uint8_t mode_raw = data[10];
        uint8_t freq = data[11];   // 闪烁频率档位
        uint8_t soc = data[12];    // 电量，当前未使用

        (void)soc;

        gunid = data[9];

        /*
         * gunid = 0：控制全部 30 颗
         * gunid = 1：控制枪1，默认 LED1~LED15
         * gunid = 2：控制枪2，默认 LED16~LED30
         */
        if (gunid > 2)
        {
            SendReply(cmd, gunid, 0x01, NULL);
            return 0;
        }

        /*
         * 频率转换：
         * 上位机 freq = 1~20 时，转换为 100ms~2000ms。
         * 如果 freq 非法，默认 100ms。
         */
        uint32_t blink = (freq >= 1 && freq <= 20) ? (freq * 100) : 100;

        /*
         * 模式转换：
         * 上位机协议模式 -> 内部 LED 模式
         */
        switch (mode_raw)
        {
        case 0x01:
            LED_mode = LED_MODE_SOLID;
            break;

        case 0x02:
            LED_mode = LED_MODE_BLINK;
            break;

        case 0x03:
            LED_mode = LED_MODE_FLOW;
            break;
				
				case 0x04:
            LED_mode = LED_MODE_BREATH;
            break;

        case 0x05:
            LED_mode = LED_MODE_LIGHTSHOW;
            break;
				case 0x06:
						LED_mode = LED_MODE_BATTERY;
						break;

        default:
            LED_mode = LED_MODE_SOLID;
            break;
        }

        /*
         * 灯光秀模式 main.c 里检测到 LED_MODE_LIGHTSHOW 后，会自己周期性切换灯效。
         */
        if (gunid == 0 && LED_mode == LED_MODE_LIGHTSHOW)
        {
            if (Cur_LED_mode != LED_mode)
            {
                Cur_LED_mode = LED_mode;

                for (uint8_t i = 0; i < GUN_MAX_NUM; i++)
                {
                    last_r[i] = 0xFF;
                    last_g[i] = 0xFF;
                    last_b[i] = 0xFF;
                    last_mode[i] = 0xFF;
                    last_freq[i] = 0xFF;
                }

                SendReply(cmd, gunid, 0x00, NULL);
                return 1;
            }
            else
            {
                SendReply(cmd, gunid, 0x00, NULL);
                return 1;
            }
        }

        /*
         * 如果从灯光秀切回普通模式，更新当前模式。
         */
        if (Cur_LED_mode != LED_mode)
        {
            Cur_LED_mode = LED_mode;
        }

        /*
         * 避免重复刷新：
         * 如果同一把枪的颜色、模式、频率都没变化，直接回复成功。
         */
        if (R == last_r[gunid] &&
            G == last_g[gunid] &&
            B == last_b[gunid] &&
            LED_mode == last_mode[gunid] &&
            freq == last_freq[gunid] &&
						soc == last_soc[gunid])
        {
            SendReply(cmd, gunid, 0x00, NULL);
            return 1;
        }

        last_r[gunid] = R;
        last_g[gunid] = G;
        last_b[gunid] = B;
        last_mode[gunid] = LED_mode;
        last_freq[gunid] = freq;
				last_soc[gunid] = 0xFF;;

        /*
         * 不再把 RGB 转成 LED_COLOR_T 枚举，
         * 不再先 LED_Control(...OFF) 再 LED_Control(...ON)，
         * 而是直接把 R/G/B 亮度传给 led.c。
         */
        if (LED_mode == LED_MODE_BATTERY)
				{
						LED_ControlBattery(gunid, soc);
				}
				else
				{
						LED_ControlRGB(gunid, R, G, B, LED_mode, blink);
				}

				SendReply(0x01, gunid, 0x00, NULL);
				return 1;
						}

    // ==================== 命令0x02：查询固件版本 ====================
    else if (cmd == 0x02 && data_len == 0)
    {
        uint8_t version[3] = {
            MAJOR_VERSION,
            MINOR_VERSION,
            PATCH_VERSION
        };

        /*
         * 查询版本没有 gunid，回复里的 gunid 对 0x02 命令不会被使用。
         */
        SendReply(0x02, 0x00, 0x00, version);
        return 1;
    }

    // 不支持的命令
    SendReply(cmd, gunid, 0x01, NULL);
    return 0;
}

uint8_t pwmtestdate[10] = {0};

uint8_t AAA = 0;
uint8_t BBB = 0;
static void CtrlPWM(uint16_t length, uint8_t *data)
{
    uint8_t pwmcolor;
    uint8_t pwmrate = 0;
    //    if(data[0] == 0x47 && data[1] == 0x51)
    //    {
    //        PWM_Control(LED_NUM_ALL, 0, 0);
    //
    //        pwmcolor = 0;
    //        pwmcolor = (data[3] & 0x18) >> 3;
    //        pwmrate = (data[3] & 0xE0) >> 5;
    //        pwmrate = pwmrate % 5;
    //        PWM_Control(LED_NUM_1, pwmcolor, pwmrate);

    //        pwmcolor = 0;
    //        pwmcolor = (data[4] & 0x18) >> 3;
    //        pwmrate = (data[4] & 0xE0) >> 5;
    //        pwmrate = pwmrate % 5;
    //        PWM_Control(LED_NUM_2, pwmcolor, pwmrate);

    //        pwmcolor = 0;
    //        pwmcolor = (data[5] & 0x18) >> 3;
    //        pwmrate = (data[5] & 0xE0) >> 5;
    //        pwmrate = pwmrate % 5;
    //        PWM_Control(LED_NUM_3, pwmcolor, pwmrate);
    //    }
    {
        PWM_Control(LED_NUM_ALL, 0, 0);

        pwmcolor = 0;
        //        pwmcolor = (pwmtestdate[3] & 0x18) >> 3;
        //        pwmrate = (pwmtestdate[3] & 0xE0) >> 5;
        pwmcolor = AAA;
        pwmrate = BBB;
        pwmrate = pwmrate % 5;
        PWM_Control(LED_NUM_1, pwmcolor, pwmrate);

        pwmcolor = 0;
        pwmcolor = (pwmtestdate[4] & 0x18) >> 3;
        pwmrate = (pwmtestdate[4] & 0xE0) >> 5;

        pwmcolor = 0;
        pwmcolor = (pwmtestdate[5] & 0x18) >> 3;
        pwmrate = (pwmtestdate[5] & 0xE0) >> 5;
        pwmrate = pwmrate % 5;
        PWM_Control(LED_NUM_3, pwmcolor, pwmrate);
    }
}

/*********远程固件升级*******/
static void DealUpdate(uint16_t length, uint8_t *data, uint32_t tick)
{
    static uint8_t packid = 0;
    static uint32_t writeAddr = 0;
    static uint32_t recvLength = 0;
    static uint32_t updateTick = 0;
    static UPDATESTEP_T updateStep = RECV_FRAME_INFO;

    uint16_t crc = 0;
    uint8_t reply_len = 0;
    uint8_t replyBuf[32] = {0};
    FRAME_UPDATE *frame = (FRAME_UPDATE *)data;

    if (length == 124)
    {
        // CRCУ��
        crc = CRC16(data, frame->length + 2);
        if (frame->crch == ((crc >> 8) & 0xFF) && frame->crcl == (crc & 0xFF))
        {
            onlineTick = tick;
            updateTick = tick;
            if (updateStep == RECV_FRAME_INFO) // ���յ�һ֡���ݣ�Ϊ�̼���Ϣ
            {
                packid = 0;
                recvLength = 0;
                writeAddr = APP_BACKUP_ADDRESS;
                // ���APP��������
                ClearAppBackupArea();
                // У��֡ID�ͳ���
                if (frame->length == (sizeof(FIRMWAREINFO_t)) && frame->packid == packid)
                {
                    memcpy(&frame_info, frame->data, sizeof(frame_info));
                    if (frame_info.FirmwareSize > 0)
                    {
                        packid++;
                        updateStep = RECV_FRAME_DATA;
                    }
                }
            }
            else if (updateStep == RECV_FRAME_DATA) // ���չ̼�����
            {
                // У��֡ID�ͳ���
                if ((recvLength + frame->length) < APP_BACKUP_SIZE && frame->packid == packid)
                {
                    // ��������
                    packid++;
                    recvLength += frame->length;
                    Flash_Program(writeAddr, (void *)(frame->data), sizeof(frame->data) / 4);
                    writeAddr += sizeof(frame->data);
                }
                else
                {
                    // ���ݽ��մ���
                    updateStep = RECV_FRAME_INFO;
                }
            }
            // ��Ҫ�ظ�
            replyBuf[reply_len++] = frame->packid;
            replyBuf[reply_len++] = (recvLength >> 24) & 0xFF;
            replyBuf[reply_len++] = (recvLength >> 16) & 0xFF;
            replyBuf[reply_len++] = (recvLength >> 8) & 0xFF;
            replyBuf[reply_len++] = (recvLength) & 0xFF;
            // ���CRC
            crc = CRC16(replyBuf, reply_len);
            replyBuf[reply_len++] = (crc >> 8) & 0xFF;
            replyBuf[reply_len++] = (crc) & 0xFF;

            Serial_Send(replyBuf, reply_len);
        } // end CRC
    }
    // ���ճ�ʱ
    if ((updateTick != 0) && ((tick - updateTick) > 1000))
    {
        updateTick = 0;
        if (frame_info.FirmwareSize != 0 && frame_info.FirmwareSize == recvLength)
        {
            ClearUpdateInfo();
            // �̼���Ϣд��flash
            Flash_Program(FRIMWARE_INFO_ADDRESS, (void *)(&frame_info), sizeof(frame_info) / 4);
            // ��������ʼ��֤������APP
            NVIC_SystemReset();
        }
        else
        {
            // �̼���Ϣ��ƥ�䣬�˳�����
            updateStep = RECV_FRAME_INFO;
        }
    }
}

/*******离线报警，代码注释屏蔽***************/
void CheckOnline(uint32_t tick)
{
    static uint8_t pollingSta = 0;
    static uint32_t pollingTick = 0;
    //    if(!IsOnline(tick) && (tick - pollingTick) > 1000)
    //    {
    //        pollingTick = tick;
    //        switch(pollingSta)
    //        {
    //        case 0:
    ////            LED_Control(LED_NUM_ALL, (LED_COLOR_ALL), LED_OFF, 0);
    ////            LED_Control(LED_NUM_ALL, (LED_COLOR_T)(LED_COLOR_R), LED_ON, 0);
    //            pollingSta = 1;
    //            break;
    //        case 1:
    //            LED_Control(LED_NUM_ALL, (LED_COLOR_ALL), LED_OFF, 0);
    //            LED_Control(LED_NUM_ALL, (LED_COLOR_T)(LED_COLOR_B), LED_ON, 0);
    //            pollingSta = 2;
    //            break;
    //        case 2:
    //            LED_Control(LED_NUM_ALL, (LED_COLOR_ALL), LED_OFF, 0);
    //            LED_Control(LED_NUM_ALL, (LED_COLOR_T)(LED_COLOR_G), LED_ON, 0);
    //            pollingSta = 3;
    //            break;
    //        case 3:
    //            LED_Control(LED_NUM_ALL, (LED_COLOR_ALL), LED_OFF, 0);
    //            LED_Control(LED_NUM_ALL, (LED_COLOR_T)(LED_COLOR_R | LED_COLOR_B), LED_ON, 0);
    //            pollingSta = 4;
    //            break;
    //        case 4:
    //            LED_Control(LED_NUM_ALL, (LED_COLOR_ALL), LED_OFF, 0);
    //            LED_Control(LED_NUM_ALL, (LED_COLOR_T)(LED_COLOR_G | LED_COLOR_B), LED_ON, 0);
    //            pollingSta = 5;
    //            break;
    //        case 5:
    //            LED_Control(LED_NUM_ALL, (LED_COLOR_ALL), LED_OFF, 0);
    //            LED_Control(LED_NUM_ALL, (LED_COLOR_T)(LED_COLOR_R | LED_COLOR_G), LED_ON, 0);
    //            pollingSta = 3;
    //            break;
    //        default:
    //            pollingSta = 0;
    //            break;
    //        }
    //    }
}

/******判断上位机是否在线*****/
uint8_t IsOnline(uint32_t tick)
{
    return (tick - onlineTick) < OFFLINE_CHECK_TIME;
}
