#include "BSP_DS18B20.h"
#include <string.h>
#include "BSP_ONEWIRE.h"
#include "FreeRTOS.h"
#include "semphr.h"

#include "rtt_log.h"

static Platform_OneWire_t g_oneWire = {
    .rcu = DS18B20_GPIO_RCU,
    .port = DS18B20_GPIO_PORT,
    .pin = DS18B20_GPIO_PIN
};

static DS18B20_Object_t g_ds18b20;

/**
 * @brief  DS18B20 CRC8 校验（多项式 0x8C = x^8 + x^5 + x^4 + 1）
 * @param  data: 待校验数据（不含末尾CRC字节）
 * @param  len:  数据长度
 * @retval 计算出的CRC8值
 * @note   DS18B20 读暂存器共9字节，前8字节为数据，第9字节为CRC8
 */
static uint8_t ds18b20_crc8(const uint8_t *data, uint8_t len)
{
    uint8_t crc = 0;
    uint8_t i, j;

    for (i = 0; i < len; i++) {
        crc ^= data[i];
        for (j = 0; j < 8; j++) {
            if (crc & 0x01) {
                crc = (crc >> 1) ^ 0x8C;
            } else {
                crc >>= 1;
            }
        }
    }

    return crc;
}

/**
 * @brief  DS18B20启动温度转换
 * @param  void
 * @retval true-成功,false-失败
 */
bool ds18b20_start_convert(void)
{
    DS18B20_Object_t *self = (DS18B20_Object_t *)&g_ds18b20; 

    if (xSemaphoreTake(self->mutexSem, DS18B20_LOCK_TIMEOUT) != pdPASS) {
        return false;
    }

    onewire_reset(self->ow_dev);
    onewire_check(self->ow_dev);

    onewire_write_byte(self->ow_dev, DS18B20_CMD_SKIP_ROM);
    onewire_write_byte(self->ow_dev, DS18B20_CMD_CONVERT);

    xSemaphoreGive(self->mutexSem);

    return true;
}

/**
 * @brief  DS18B20读取温度
 * @param  void
 * @retval true-成功,false-失败
 */
bool ds18b20_read_temp(void)
{
    DS18B20_Object_t *self = (DS18B20_Object_t *)&g_ds18b20; 

    uint8_t temp_raw[9] = {0};
    uint16_t temp_val = 0;
    int16_t signed_temp = 0;
    float temp_c = 0.0f;
    uint8_t crc_calc = 0;

    if (xSemaphoreTake(self->mutexSem, DS18B20_LOCK_TIMEOUT) != pdPASS) {
        return false;
    }
  
    onewire_reset(self->ow_dev);
    if (onewire_check(self->ow_dev) != 0) {
        /* 传感器不存在/复位无应答，放弃本次读取，保留上次有效值 */
        xSemaphoreGive(self->mutexSem);
        return false;
    }

    onewire_write_byte(self->ow_dev, DS18B20_CMD_SKIP_ROM);
    onewire_write_byte(self->ow_dev, DS18B20_CMD_READ_SCR);
    
    /* DS18B20 读暂存器：温度低字节 + 温度高字节 + TH + TL + 配置 + 保留*3 + CRC8 */
    for (uint8_t i = 0; i < 9; i++) {
        temp_raw[i] = onewire_read_byte(self->ow_dev);
    }

    /* CRC8 校验：前8字节数据计算CRC，与第9字节比对，不匹配则数据损坏 */
    crc_calc = ds18b20_crc8(temp_raw, 8);
    if (crc_calc != temp_raw[8]) {
        /* 总线受干扰/时序错乱导致数据损坏，丢弃本次结果 */
        xSemaphoreGive(self->mutexSem);
        return false;
    }

    temp_val = temp_raw[1] << 8 | temp_raw[0];
    signed_temp = (int16_t)temp_val;
    temp_c  = (float)signed_temp * 0.0625f;

    /* DS18B20 上电复位默认 0x0550 = 85.0℃，须严格排除（<85.0，而非 <=85.0）；
     * 同时限定在物理量程 -55℃ ~ +125℃ 内，过滤异常跳变 */
    if (temp_c > -55.0f && temp_c < 85.0f) {
        self->temp_c = temp_c;
    }

    xSemaphoreGive(self->mutexSem);
    return true;
}

/**
 * @brief  DS18B20读取温度
 * @param  void
 * @retval 实际温度数据
 */
float ds18b20_get_temp(void)
{
    DS18B20_Object_t *self = (DS18B20_Object_t *)&g_ds18b20; 
    float tmp = 0.0f;
    
    if (xSemaphoreTake(self->mutexSem, DS18B20_LOCK_TIMEOUT) != pdPASS) {
        return false;
    }

    tmp = self->temp_c;

    xSemaphoreGive(self->mutexSem);
    
    return tmp;
}

void ds18b20_set_resolution(uint8_t res)
{
    uint8_t cfg_val = 0; 
    DS18B20_Object_t *self = (DS18B20_Object_t *)&g_ds18b20;
    uint8_t th_val = 0;
    uint8_t tl_val = 0;

    if (xSemaphoreTake(self->mutexSem, DS18B20_LOCK_TIMEOUT) != pdPASS) {
        return ;
    }

    onewire_reset(self->ow_dev);
    onewire_check(self->ow_dev);

    onewire_write_byte(self->ow_dev, DS18B20_CMD_SKIP_ROM);
    onewire_write_byte(self->ow_dev, DS18B20_CMD_READ_SCR);
    
    onewire_read_byte(self->ow_dev); 
    onewire_read_byte(self->ow_dev); 
    th_val = onewire_read_byte(self->ow_dev);
    tl_val = onewire_read_byte(self->ow_dev);
    cfg_val = onewire_read_byte(self->ow_dev);

    // APP_PRINTF("th_val:0x%x, tl_val:0x%x, cfg_val:0x%x\r\n", th_val, tl_val, cfg_val);
    switch (res) {
        case DS18B20_RESOLUTION_9:
            cfg_val = 0x1F;
        break;
        case DS18B20_RESOLUTION_10:
            cfg_val = 0x3F;
        break;
        case DS18B20_RESOLUTION_11:
            cfg_val = 0x5F;
        break;
        case DS18B20_RESOLUTION_12:
            cfg_val = 0x7F;
        break;
        default :
        xSemaphoreGive(self->mutexSem);
        return ;
    }

    onewire_reset(self->ow_dev);
    onewire_check(self->ow_dev);

    onewire_write_byte(self->ow_dev, DS18B20_CMD_SKIP_ROM);
    onewire_write_byte(self->ow_dev, DS18B20_CMD_WRITE_SCR);

    onewire_write_byte(self->ow_dev, th_val);
    onewire_write_byte(self->ow_dev, tl_val);
    onewire_write_byte(self->ow_dev, cfg_val);
    
    xSemaphoreGive(self->mutexSem);
}


/**
 * @brief  DS18B20初始化
 * @param  void
 * @retval void
 */
void ds18b20_init(void)
{
    DS18B20_Object_t *self = (DS18B20_Object_t *)&g_ds18b20; 

    self->ow_dev = &g_oneWire;
    self->temp_c = 0.0f;
    self->is_ready = true;
    self->mutexSem = xSemaphoreCreateMutex();
    onewire_init(self->ow_dev);

    // DWT_Init();

    onewire_reset(self->ow_dev);
    onewire_check(self->ow_dev);
    ds18b20_start_convert();
    //ds18b20_set_resolution(DS18B20_RESOLUTION_11);
}

