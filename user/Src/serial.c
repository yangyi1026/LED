#include "serial.h"
#include "buffer.h"
#include "led.h"
#include "systick.h"

#define RS485_TxEn gpio_bit_set(GPIOA, GPIO_PIN_8)      // PA8=1 发送模式
#define RS485_RxEn gpio_bit_reset(GPIOA, GPIO_PIN_8)  // PA8=0 接收模式

// 静态环形缓冲区：接收/发送缓存（防止数据丢失）
static BUFFER_T serial_rx_buf = {0};   // 接收缓冲区
static BUFFER_T serial_tx_buf = {0};   // 发送缓冲区
static volatile uint32_t sendEndTick = 0;

// 启动 DMA 发送（通道3）
void Serial_StartTxDMA(uint16_t length, uint8_t *data)
{
    dma_channel_disable(DMA0, DMA_CH3);  // 先关闭通道

    dma_transfer_number_config(DMA0, DMA_CH3, length);	 // 设置传输长度
    dma_memory_address_config(DMA0, DMA_CH3, (uint32_t)data);	// 设置数据地址

    dma_channel_enable(DMA0, DMA_CH3); 	 // 开启DMA，自动发送
}

// 启动 DMA 接收（通道4）
void Serial_StartRxDMA(uint16_t length, uint8_t *data)
{
    dma_channel_disable(DMA0, DMA_CH4);

    dma_transfer_number_config(DMA0, DMA_CH4, length);
    dma_memory_address_config(DMA0, DMA_CH4, (uint32_t)data);

    dma_channel_enable(DMA0, DMA_CH4);
}


void DMA0_Channel3_IRQHandler()
{
	// 判断：DMA发送完成标志
    if (dma_interrupt_flag_get(DMA0, DMA_CH3, DMA_INT_FLAG_FTF))
    {
        dma_interrupt_flag_clear(DMA0, DMA_CH3, DMA_INT_FLAG_FTF);// 清中断
				// 等待串口最后一个字节发送完毕（硬件必须等待）
        while (!usart_flag_get(USART0, USART_FLAG_TC));

        BUF_PopDone(&serial_tx_buf);			// 释放发送缓冲区
        sendEndTick = get_systick();			// 记录发送完成时间
    }
}


//DMA 接收满中断（CH4）
void DMA0_Channel4_IRQHandler()
{
    if (dma_interrupt_flag_get(DMA0, DMA_CH4, DMA_INT_FLAG_FTF))
    {
        dma_interrupt_flag_clear(DMA0, DMA_CH4, DMA_INT_FLAG_FTF);

        BUFFER_NODE_T *rxNode = BUF_GetIdleNode(&serial_rx_buf);

        rxNode->length = BUFFER_SIZE;

        if (!BUF_IsFull(&serial_rx_buf))
        {
            BUF_PushDone(&serial_rx_buf);
        }

        rxNode = BUF_GetIdleNode(&serial_rx_buf);

        Serial_StartRxDMA(BUFFER_SIZE, rxNode->data);

        //        LED_ComFlip();
    }
}

//串口空闲中断
void USART0_IRQHandler()
{
    if (usart_interrupt_flag_get(USART0, USART_INT_FLAG_IDLE))
    {
        USART_STAT0(USART0);
        USART_DATA(USART0);

        dma_channel_disable(DMA0, DMA_CH4);
        usart_interrupt_flag_clear(USART0, USART_INT_FLAG_IDLE);

        BUFFER_NODE_T *rxNode = BUF_GetIdleNode(&serial_rx_buf);

        rxNode->length = BUFFER_SIZE - dma_transfer_number_get(DMA0, DMA_CH4);

        if (!BUF_IsFull(&serial_rx_buf) && rxNode->length > 0)
        {
            BUF_PushDone(&serial_rx_buf);
        }

        rxNode = BUF_GetIdleNode(&serial_rx_buf);

        Serial_StartRxDMA(BUFFER_SIZE, rxNode->data);

        //        LED_ComFlip();
    }
}


// void Serial_DealSend(uint32_t tick)
//{
//     static uint32_t sendTick = 0;

//		//sendEndTick > 1��ʾ�Ѿ������ݷ������
//    if(sendEndTick > 1)
//		{
//			//���������ʱ�������ģʽ
//			if((tick - sendEndTick) > 5)
//			{
//        sendEndTick = 0;
//        RS485_RxEn;
//			}
//		}
//		//sendEndTick == 0��ʾ��ǰû�����ݷ��ͣ��ڽ���ģʽ�������������ݾͷ���
//    else if(sendEndTick == 0 && !BUF_IsEmpty(&serial_tx_buf))
//    {
//        if((tick - sendTick) > 5)
//        {
//						//sendEndTick = 1��ʾ���������ڷ���
//            sendTick = tick;
//						sendEndTick = 1;
//						//���뷢��ģʽ
//            RS485_TxEn;
//						//��ȡ��ǰ�ɷ��͵����ݽڵ�
//            BUFFER_NODE_T *dataNode = BUF_GerDataNode(&serial_tx_buf);
//						//����DMA����
//            Serial_StartTxDMA(dataNode->length, dataNode->data);
//        }
//    }
//}

//RS485 发送处理函数
void Serial_DealSend(uint32_t tick)
{
    static uint32_t sendTick = 0;

	// 1. 发送完成 → 延时 → 切回接收模式
    if (sendEndTick > 1)
    {

        if ((tick - sendEndTick) > 1) 
        {

            while (!usart_flag_get(USART0, USART_FLAG_TC));	// 等待发送完毕
            sendEndTick = 0;
            RS485_RxEn;   // 切换为接收模式（默认保持接收）
        }
    }
	  // 2. 有数据要发送 → 切发送模式 → 启动DMA
    else if (sendEndTick == 0 && !BUF_IsEmpty(&serial_tx_buf))
    {
        if ((tick - sendTick) > 1)
        {
            sendTick = tick;
            sendEndTick = 1;
            RS485_TxEn;  // 切换为发送模式

					 // 小延时：等待RS485芯片稳定
            for (volatile int i = 0; i < 10; i++);

            BUFFER_NODE_T *dataNode = BUF_GerDataNode(&serial_tx_buf);
            Serial_StartTxDMA(dataNode->length, dataNode->data);
        }
    }
}

void HeartBeatSend(void)
{
    // 清空发送缓冲区
    while (!BUF_IsEmpty(&serial_tx_buf))
    {
        Serial_DealSend(get_systick());
    }

    // 延时3ms
    uint32_t tick = get_systick();
    while (get_systick() - tick < 3);

    // 发送固定4字节心跳包
    uint8_t sendData[4] = {0, 1, 0, 0};
    Serial_Send(sendData, 4);
}


//对外发送 / 读取接口
void Serial_Send(uint8_t *data, uint16_t length)
{
    // 等待上一帧发送完成
    while (!BUF_IsEmpty(&serial_tx_buf) || sendEndTick != 0)
    {
        Serial_DealSend(get_systick());
    }

    BUF_Push(&serial_tx_buf, length, data);
}

uint16_t Serial_Read(uint8_t *data)
{
    return BUF_Pop(&serial_rx_buf, data);
}


//串口初始化函数
void Serial_Init()
{
    BUFFER_NODE_T *rxNode = BUF_GetIdleNode(&serial_rx_buf);

		// 1. 开启时钟：USART0 + GPIOA + DMA0
    rcu_periph_clock_enable(RCU_USART0);
    rcu_periph_clock_enable(RCU_GPIOA);
    rcu_periph_clock_enable(RCU_DMA0);
		
		// 2. 配置GPIO
    gpio_init(GPIOA, GPIO_MODE_OUT_PP, GPIO_OSPEED_50MHZ, GPIO_PIN_8); // RS485收发控制
    gpio_init(GPIOA, GPIO_MODE_AF_PP, GPIO_OSPEED_50MHZ, GPIO_PIN_9);  // 485-TX
    gpio_init(GPIOA, GPIO_MODE_IPU, GPIO_OSPEED_50MHZ, GPIO_PIN_10);   // 485-RX

		// 3. 串口参数配置
    usart_deinit(USART0);
    usart_baudrate_set(USART0, 19200U);  //波特率
    usart_parity_config(USART0, USART_PM_EVEN);// 偶校验
    usart_word_length_set(USART0, USART_WL_9BIT); // 9位数据位
    usart_stop_bit_set(USART0, USART_STB_1BIT);// 1位停止位

    usart_receive_config(USART0, USART_RECEIVE_ENABLE);
    usart_transmit_config(USART0, USART_TRANSMIT_ENABLE);

    // 4. 开启串口DMA收发
    usart_dma_transmit_config(USART0, USART_DENT_ENABLE);
    usart_dma_receive_config(USART0, USART_DENR_ENABLE);
    usart_enable(USART0);

		// 5. 开启串口空闲中断（接收帧结束判断）
    usart_interrupt_enable(USART0, USART_INT_IDLE); 

    usart_interrupt_flag_clear(USART0, USART_INT_FLAG_TC);
    usart_interrupt_flag_clear(USART0, USART_INT_FLAG_IDLE);

    USART_STAT0(USART0);
    USART_DATA(USART0);

    nvic_irq_enable(USART0_IRQn, 0, 0);

		// 6. 配置DMA接收通道（CH4）
    dma_parameter_struct dmarx_init_struct;
    dma_deinit(DMA0, DMA_CH4);
    dma_struct_para_init(&dmarx_init_struct);
    dmarx_init_struct.direction = DMA_PERIPHERAL_TO_MEMORY;
    dmarx_init_struct.memory_inc = DMA_MEMORY_INCREASE_ENABLE;
    dmarx_init_struct.memory_width = DMA_MEMORY_WIDTH_8BIT;
    dmarx_init_struct.periph_addr = ((uint32_t)&USART_DATA(USART0));
    dmarx_init_struct.periph_inc = DMA_PERIPH_INCREASE_DISABLE;
    dmarx_init_struct.periph_width = DMA_PERIPHERAL_WIDTH_8BIT;
    dmarx_init_struct.priority = DMA_PRIORITY_ULTRA_HIGH;
    dma_init(DMA0, DMA_CH4, &dmarx_init_struct);
    /* configure DMA mode */
    dma_circulation_disable(DMA0, DMA_CH4);
    dma_interrupt_enable(DMA0, DMA_CH4, DMA_INTF_GIF);
    dma_interrupt_enable(DMA0, DMA_CH4, DMA_INTF_FTFIF);
    nvic_irq_enable(DMA0_Channel4_IRQn, 0, 0);

    // 7. 配置DMA发送通道（CH3）
    dma_parameter_struct dmatx_init_struct;
    /* deinitialize DMA channel3(USART0 tx) */
    dma_deinit(DMA0, DMA_CH3);
    dma_struct_para_init(&dmatx_init_struct);
    dmatx_init_struct.direction = DMA_MEMORY_TO_PERIPHERAL;
    dmatx_init_struct.memory_inc = DMA_MEMORY_INCREASE_ENABLE;
    dmatx_init_struct.memory_width = DMA_MEMORY_WIDTH_8BIT;
    dmatx_init_struct.periph_addr = ((uint32_t)&USART_DATA(USART0));
    dmatx_init_struct.periph_inc = DMA_PERIPH_INCREASE_DISABLE;
    dmatx_init_struct.periph_width = DMA_PERIPHERAL_WIDTH_8BIT;
    dmatx_init_struct.priority = DMA_PRIORITY_ULTRA_HIGH;
    dma_init(DMA0, DMA_CH3, &dmatx_init_struct);
    /* configure DMA mode */
    dma_circulation_disable(DMA0, DMA_CH3);
    dma_interrupt_enable(DMA0, DMA_CH3, DMA_INTF_GIF);
    dma_interrupt_enable(DMA0, DMA_CH3, DMA_INTF_FTFIF);
    nvic_irq_enable(DMA0_Channel3_IRQn, 0, 0);

    Serial_StartRxDMA(BUFFER_SIZE, rxNode->data);

    RS485_RxEn;
}
