/*!
    \file    CM2248.c
    \brief   CM2248 driver

    \version 2025-8-25, V1, firmware for GD32F4xx
*/
#include "BSP_CM2248.h"
#include "systick.h"

/*********************************************
 * 函数名：CM2248_delay_us
 * 描  述：基于循环的微秒延时函数（用于CM2248通信，不依赖SysTick）
 * 输  入：count - 延时微秒数
 * 输  出：无
 * 说  明：此函数用于RTOS环境中的CM2248通信，不依赖SysTick中断
 *         使用循环延时实现，延时精度取决于CPU频率
 *         每个循环大约消耗3-4个CPU周期（包含__NOP()）
 ********************************************/
// static void CM2248_delay_us(uint32_t count)
// {
//     volatile uint32_t i, j;
//     for (i = 0; i < count; i++) {
//         // 每个循环约1微秒（需要根据实际CPU频率调整）
//         for (j = 0; j < 40; j++) {  // 40是经验值，可根据实际测试调整
//             __NOP();
//         }
//     }
// }

#define CM2248_delay_us(us)  delay_us_nop(us)
#if 1
void cm2248_init(void){

    rcu_periph_clock_enable(CLK_RCU);//使能时钟
    rcu_periph_clock_enable(DOUTB_RCU);//使能时钟
    rcu_periph_clock_enable(CONVST_A_RCU);//使能时钟


    gpio_mode_set(CLK_PORT,GPIO_MODE_OUTPUT,GPIO_PUPD_NONE,CLK_PIN);//设置为推挽输出
    gpio_mode_set(RESET_PORT,GPIO_MODE_OUTPUT,GPIO_PUPD_NONE,RESET_PIN);//设置为推挽输出
    gpio_mode_set(CS_PORT,GPIO_MODE_OUTPUT,GPIO_PUPD_NONE,CS_PIN);//设置为推挽输出
    gpio_mode_set(CONVST_A_PORT,GPIO_MODE_OUTPUT,GPIO_PUPD_NONE,CONVST_A_PIN);//设置为推挽输出
    gpio_mode_set(CONVST_B_PORT,GPIO_MODE_OUTPUT,GPIO_PUPD_NONE,CONVST_B_PIN);//设置为推挽输出
 

    gpio_mode_set(DOUTA_PORT, GPIO_MODE_INPUT, GPIO_PUPD_NONE, DOUTA_PIN);//设置为输入模式
    gpio_mode_set(DOUTB_PORT, GPIO_MODE_INPUT, GPIO_PUPD_NONE, DOUTB_PIN);//设置为输入模式
    gpio_mode_set(FRSTDATA_PORT, GPIO_MODE_INPUT, GPIO_PUPD_NONE, FRSTDATA_PIN);//设置为输入模式
    gpio_mode_set(ADC_BUSY_PORT, GPIO_MODE_INPUT, GPIO_PUPD_NONE, ADC_BUSY_PIN);//设置为输入模式

    CM2248_RESET_L;
    CM2248_CLK_L;
    CM2248_CS_H;
    CM2248_CONVST_A_L;
    CM2248_CONVST_B_L;
    cm2248_reset();
    CM2248_delay_us(1);
    cm2248_start_conv();
    // CM2248_delay_us(1);
    // cm2248_start_conv(1);
}

#if 0
void cm2248_start_conv(uint8_t sta)
{
    if (sta == 0) {
        CM2248_CONVST_A_L;
        CM2248_CONVST_B_L;
    }
    else {
        CM2248_CONVST_A_H;
        CM2248_CONVST_B_H;
    }
}
#else
void cm2248_start_conv(void)
{
    CM2248_CONVST_A_L;
    CM2248_CONVST_B_L;
    __NOP();
    __NOP();
    __NOP();
    CM2248_CONVST_A_H;
    CM2248_CONVST_B_H;
}
#endif

uint16_t cm2248_start_read_data(void)
{
    uint16_t usdata = 0;
    int i = 0;

    CM2248_CS_L;    
    for (i = 15; i >= 0; i--)
    {
        CM2248_CLK_H;
        if(CM2248_ADC_DOUTA)
        {
            usdata |= (1 << i);
        }
        CM2248_CLK_L;
    }
    CM2248_CS_H;
    return usdata;
}

void cm2248_reset(void)
{
    CM2248_RESET_H;
    CM2248_delay_us(10);  
    CM2248_RESET_L;
}

void cm2248_read_both_channels(uint16_t *data_a, uint16_t *data_b)
{
    uint16_t usdata_a = 0;
    uint16_t usdata_b = 0;
    int i = 0;
    
    CM2248_CS_L;

    for (i = 15; i >= 0; i--)
    {
        CM2248_CLK_H;
        if(CM2248_ADC_DOUTA)
        {
            usdata_a |= (1 << i);
        }
        if(CM2248_ADC_DOUTB)
        {
            usdata_b |= (1 << i);
        }
        CM2248_CLK_L;
    }

    CM2248_CS_H;
    
    *data_a = usdata_a;
    *data_b = usdata_b;
}


#else 

CM224_Define CM224_data;

/**
  * @brief  复位CM2248芯片
  */
void CM2248_Reset(void)
{
	gpio_bit_set(GPIOE, GPIO_PIN_3);  // RESET高电平
    delay_us_nop(30);// 短暂延时
    gpio_bit_reset(GPIOE, GPIO_PIN_3); // RESET低电平
    delay_us_nop(100); // 等待芯片稳定  
}


/**
  * @brief  初始化SPI1为主机、只接收模式 (Mode 1, 16位数据)
  */
void CM2248_SPI1_Init(void)
{
    rcu_periph_clock_enable(RCU_SPI1);
    rcu_periph_clock_enable(RCU_GPIOA);
    /* 配置SPI1引脚: PA5(SCK), PA6(MISO) */
    gpio_af_set(GPIOA, GPIO_AF_5, GPIO_PIN_5 | GPIO_PIN_6);
    gpio_mode_set(GPIOA, GPIO_MODE_AF, GPIO_PUPD_NONE, GPIO_PIN_5 | GPIO_PIN_6);
    gpio_output_options_set(GPIOA, GPIO_OTYPE_PP, GPIO_OSPEED_50MHZ, GPIO_PIN_5 | GPIO_PIN_6);
    /* 复位并初始化SPI1 */
    spi_i2s_deinit(SPI1);
    spi_parameter_struct spi_init_struct;
    spi_struct_para_init(&spi_init_struct);
    spi_init_struct.device_mode = SPI_MASTER; // 主机模式
    spi_init_struct.trans_mode = SPI_TRANSMODE_RECEIVEONLY; // 只接收模式（CM2248只发送数据）
    spi_init_struct.frame_size = SPI_FRAMESIZE_16BIT; // 16位数据帧
    spi_init_struct.nss = SPI_NSS_SOFT; // 软件NSS管理  GPIO控制CS）
    spi_init_struct.endian = SPI_ENDIAN_MSB; // MSB先行
    spi_init_struct.clock_polarity_phase = SPI_CK_PL_LOW_PH_2EDGE; // CPOL=0, CPHA=1 (Mode 1)
    spi_init_struct.prescale = SPI_PSC_8; // 设置SPI时钟分频，例如APB2时钟108MHz / 8 = 13.5MHz (<16MHz)
    spi_init(SPI1, &spi_init_struct);
    /* 使能SPI1的DMA接收请求 */
    spi_dma_enable(SPI1, SPI_DMA_RECEIVE);
    spi_enable(SPI1);
}


/**
  * @brief  配置 DMA0 Channel 2 用于 SPI1 RX
  * @note   GD32F470 使用 dma_single_data_parameter_struct
  */
void cm2248_dma_config(CM224_Define *data)
{
    dma_single_data_parameter_struct dma_init_struct;
    /* 使能 DMA0 时钟 */
    rcu_periph_clock_enable(RCU_DMA0);
    /* 重置 DMA 通道配置 */
    dma_deinit(DMA0, DMA_CH2);
    /* 初始化结构体为 0 */
    memset(&dma_init_struct, 0, sizeof(dma_single_data_parameter_struct));

    /* 配置 DMA 参数 */
    dma_init_struct.periph_addr  = (uint32_t)&SPI_DATA(SPI1);       // SPI1 数据寄存器地址
    dma_init_struct.periph_inc   = DMA_PERIPH_INCREASE_DISABLE;     // 外设地址固定
    dma_init_struct.memory0_addr = (uint32_t)data->ADC_RxBuf;       // 定义的接收缓冲区地址
    dma_init_struct.periph_memory_width = DMA_MEMORY_WIDTH_8BIT;   // 外设宽度 8-bit
    dma_init_struct.memory_inc   = DMA_MEMORY_INCREASE_ENABLE;      // 内存地址递增
    dma_init_struct.circular_mode = DMA_CIRCULAR_MODE_ENABLE; 			// 循环模式
    dma_init_struct.direction    = DMA_PERIPH_TO_MEMORY;            // 从外设(SPI)到内存
    dma_init_struct.number       = 16;                              // 传输
    dma_init_struct.priority     = DMA_PRIORITY_HIGH;               // 高优先级
    /* 初始化 DMA 单数据模式 */
    dma_single_data_mode_init(DMA0, DMA_CH2, &dma_init_struct);
    /* 配置 DMA 传输完成中断 */
    dma_interrupt_enable(DMA0, DMA_CH2, DMA_INT_FTF);     
    /*  NVIC 配置 (需在别处初始化 NVIC) */
     nvic_irq_enable(DMA0_Channel2_IRQn, 0, 0); 
    /* 注意：此时不要立即使能 DMA 通道，通常在启动 SPI 传输前再使能 */
    dma_channel_enable(DMA0, DMA_CH2); 
}
void DMA0_Channel2_IRQHandler(void)
{
    if(dma_interrupt_flag_get(DMA0, DMA_CH2, DMA_INT_FLAG_FTF))//数据传输完成触发中断
	{
        dma_interrupt_flag_clear(DMA0, DMA_CH2, DMA_INT_FLAG_FTF);
        CM224_data._over_flage = 1;// 数据已就绪
    }
}

/**
  * @brief  初始化控制CM2248的GPIO
  */
void CM2248_GPIO_Init(void)
{
    rcu_periph_clock_enable(RCU_GPIOE);
    /* 初始化CS推挽输出 */
    gpio_mode_set(GPIOE, GPIO_MODE_OUTPUT, GPIO_PUPD_NONE, GPIO_PIN_4);
    gpio_output_options_set(GPIOE, GPIO_OTYPE_PP, GPIO_OSPEED_50MHZ, GPIO_PIN_4);
    gpio_bit_set(GPIOE, GPIO_PIN_4); // 默认CS高电平
		/*RESET 推挽输出 */
    gpio_mode_set(GPIOE, GPIO_MODE_OUTPUT, GPIO_PUPD_NONE, GPIO_PIN_3);
    gpio_output_options_set(GPIOE, GPIO_OTYPE_PP, GPIO_OSPEED_50MHZ, GPIO_PIN_3);
    gpio_bit_reset(GPIOE, GPIO_PIN_3); 
    /* 初始化BUSY为输入（可配置上拉） */
    gpio_mode_set(GPIOE, GPIO_MODE_INPUT, GPIO_PUPD_PULLUP, GPIO_PIN_10);
	cm2248_dma_config(&CM224_data);
	CM2248_SPI1_Init();
	CM2248_Reset();
}

void CM2248_GET_data(CM224_Define *data)
{
	//等待BUSY电平
	int16_t temp_ADC = 0;
	if(CM2248BUSY!=SET)
	{	
		CM2248CS(1);	
		if(data->_over_flage==1)
		{
			for(uint8_t i = 0;i<8;i++)
			{
                temp_ADC =(int16_t)(data->ADC_RxBuf[i*2]<<8|data->ADC_RxBuf[i*2+1]);
                data->voltage[i] = (float) (temp_ADC * Ran_voltage)/Ran_ADC;			 		
			}
			data->_over_flage = 0;
		    CM2248CS(0);	
		}
	}
}
#endif















