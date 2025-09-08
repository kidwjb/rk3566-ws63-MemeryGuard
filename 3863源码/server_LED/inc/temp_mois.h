#ifndef __TEMP_MOIS_H
#define __TEMP_MOIS_H

#define I2C_MASTER_ADDR                   0x0
#define I2C_SET_BAUDRATE                  100000
#define PIN_MODE_GPIO                     0
#define I2C_MASTER_PIN_MODE               2
 
// SHT30 IIC 地址（7位地址）（库函数自带移位功能，此处无需再移位）
#define SHT30_IIC_ADDRESS 0x44

//SHT30命令
#define SHT30_READ_HUMITURE 0x2c06  //读温湿度
 
// 函数声明
void SHT30_init(void);
uint16_t SHT30_Read_Humiture(void);

#endif