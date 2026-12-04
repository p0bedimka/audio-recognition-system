#include "display.h"
#include "main.h"
#include "st7735.h"

extern SPI_HandleTypeDef hspi4;
extern TIM_HandleTypeDef htim1;
extern const unsigned char WeActStudiologo_160_80[];

static int32_t display_bus_init(void);
static int32_t display_write_reg(uint8_t reg, uint8_t *data, uint32_t length);
static int32_t display_read_reg(uint8_t reg, uint8_t *data);
static int32_t display_send_data(uint8_t *data, uint32_t length);
static int32_t display_receive_data(uint8_t *data, uint32_t length);
static int32_t display_get_tick(void);

static ST7735_IO_t display_io = {
    .Init     = display_bus_init,
    .DeInit   = NULL,
    .Address  = 0,
    .WriteReg = display_write_reg,
    .ReadReg  = display_read_reg,
    .SendData = display_send_data,
    .RecvData = display_receive_data,
    .GetTick  = display_get_tick,
};

static ST7735_Object_t display;

int Display_ShowLogo(void) {
    ST7735_Ctx_t context = {
        .Width       = ST7735_0_9_WIDTH,
        .Height      = ST7735_0_9_HEIGHT,
        .Orientation = ST7735_ORIENTATION_LANDSCAPE_ROT180,
        .Panel       = HannStar_Panel,
        .Type        = ST7735_0_9_inch_screen,
    };

    if (ST7735_RegisterBusIO(&display, &display_io) != ST7735_OK ||
        ST7735_LCD_Driver.Init(&display, ST7735_FORMAT_RBG565, &context) != ST7735_OK ||
        ST7735_LCD_Driver.DrawBitmap(&display, 0, 0, WeActStudiologo_160_80) != ST7735_OK) {
        return -1;
    }

    __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_2, 100);
    return 0;
}

static int32_t display_bus_init(void) {
    __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_2, 0);
    return HAL_TIMEx_PWMN_Start(&htim1, TIM_CHANNEL_2) == HAL_OK ? ST7735_OK : ST7735_ERROR;
}

static int32_t display_write_reg(uint8_t reg, uint8_t *data, uint32_t length) {
    HAL_StatusTypeDef status;

    HAL_GPIO_WritePin(LCD_CS_GPIO_Port, LCD_CS_Pin, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(LCD_WR_RS_GPIO_Port, LCD_WR_RS_Pin, GPIO_PIN_RESET);
    status = HAL_SPI_Transmit(&hspi4, &reg, 1, 100);
    if (status == HAL_OK && length > 0) {
        HAL_GPIO_WritePin(LCD_WR_RS_GPIO_Port, LCD_WR_RS_Pin, GPIO_PIN_SET);
        status = HAL_SPI_Transmit(&hspi4, data, length, 100);
    }
    HAL_GPIO_WritePin(LCD_CS_GPIO_Port, LCD_CS_Pin, GPIO_PIN_SET);
    return status == HAL_OK ? ST7735_OK : ST7735_ERROR;
}

static int32_t display_read_reg(uint8_t reg, uint8_t *data) {
    (void)reg;
    (void)data;
    return ST7735_ERROR;
}

static int32_t display_send_data(uint8_t *data, uint32_t length) {
    HAL_StatusTypeDef status;

    HAL_GPIO_WritePin(LCD_CS_GPIO_Port, LCD_CS_Pin, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(LCD_WR_RS_GPIO_Port, LCD_WR_RS_Pin, GPIO_PIN_SET);
    status = HAL_SPI_Transmit(&hspi4, data, length, 100);
    HAL_GPIO_WritePin(LCD_CS_GPIO_Port, LCD_CS_Pin, GPIO_PIN_SET);
    return status == HAL_OK ? ST7735_OK : ST7735_ERROR;
}

static int32_t display_receive_data(uint8_t *data, uint32_t length) {
    (void)data;
    (void)length;
    return ST7735_ERROR;
}

static int32_t display_get_tick(void) {
    return (int32_t)HAL_GetTick();
}
