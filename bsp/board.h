/**
 * @file    board.h
 * @brief   EK-TM4C123GXL pin assignments for the photobooth project.
 *
 * Every pin used by the project is listed here, in one place, so that pin
 * conflicts are easy to spot. Drivers include this file instead of
 * hard-coding port/pin numbers.
 *
 * TODO: choose a pin for every signal below, fill in the table, and give
 * every macro in this file a value. Check each choice against the LaunchPad
 * user's guide and the TM4C123GH6PM datasheet (pin mux table, GPIO chapter).
 * Add, rename or remove macros as your design needs.
 *
 * Pin map
 * -------
 *  Signal        TM4C pin   Notes
 *  ------------  ---------  -----------------------------------------------
 *  Debug UART TX PA1        sends debug messages to the PC (USB)
 *  Debug UART RX PA0        receives from the PC (USB)
 *  CAM SCL       PB2        camera I2C clock, needs a pull-up
 *  CAM SDA       PB3        camera I2C data, needs a pull-up
 *  CAM D0..D3    PE0..PE3   camera pixel data
 *  CAM PCLK      PE4        pixel clock, starts each DMA transfer
 *  CAM HREF      PE5        high while a row is being sent
 *  CAM VSYNC     PA6        marks the start of each frame
 *  Red LED       PF1        on-board red LED
 *  Printer RX    PC6        data from the printer
 *  Printer TX    PC7        data to the printer
 *  TFT SCK       PA2        display SPI clock
 *  TFT MOSI      PA5        display SPI data
 *  TFT CS        PA3        selects the display
 *  TFT D/C       PA4        low = command, high = data
 *  TFT RESET     PB5        resets the display
 *  Button SW1    PF4        left button, reads 0 when pressed
 *  Button SW2    PF0        right button, reads 0 when pressed, unlock first
 */
#ifndef BOARD_H
#define BOARD_H

#include <stdint.h>
#include <stdbool.h>
#include "inc/hw_memmap.h"
#include "driverlib/sysctl.h"
#include "driverlib/gpio.h"
#include "driverlib/pin_map.h"

/* ---- System -------------------------------------------------------------- */
#define BOARD_SYSCLK_HZ           80000000

/* ---- Debug UART (over the LaunchPad's USB connection) -------------------- */
#define BOARD_DEBUG_UART_BAUD     115200

/* ---- Camera: I2C control bus --------------------------------------------- */
#define BOARD_CAM_I2C_PERIPH      SYSCTL_PERIPH_I2C0
#define BOARD_CAM_I2C_BASE        I2C0_BASE
#define BOARD_CAM_I2C_GPIO_PERIPH SYSCTL_PERIPH_GPIOB
#define BOARD_CAM_I2C_GPIO_BASE   GPIO_PORTB_BASE
#define BOARD_CAM_I2C_SCL_PIN     GPIO_PIN_2
#define BOARD_CAM_I2C_SDA_PIN     GPIO_PIN_3
#define BOARD_CAM_I2C_SCL_MUX     GPIO_PB2_I2C0SCL
#define BOARD_CAM_I2C_SDA_MUX     GPIO_PB3_I2C0SDA

/* ---- Camera: pixel bus ---------------------------------------------------
 * Hint: the camera driver reads D0..D3 as the low 4 bits of ONE GPIO port,
 * and PCLK must be on a pin whose port can trigger a uDMA transfer.        */
#define BOARD_CAM_DATA_PERIPH     SYSCTL_PERIPH_GPIOE
#define BOARD_CAM_DATA_BASE       GPIO_PORTE_BASE //port the dma reads from
#define BOARD_CAM_D_MASK          0xF            // 0000 1111 = PE0, PE1, PE2, PE3 (D0, D1, D2, D3) (DATA)
#define BOARD_CAM_PCLK_PIN        GPIO_PIN_4  //triggers the DMA
#define BOARD_CAM_HREF_PIN        GPIO_PIN_5

/* ---- Camera: frame sync -------------------------------------------------- */
#define BOARD_CAM_VSYNC_PERIPH    SYSCTL_PERIPH_GPIOA
#define BOARD_CAM_VSYNC_BASE      GPIO_PORTA_BASE
#define BOARD_CAM_VSYNC_PIN       GPIO_PIN_6

/* ---- Printer: MC582H (UART) ---------------------------------------------- */
#define BOARD_PRN_UART_PERIPH     SYSCTL_PERIPH_UART3
#define BOARD_PRN_UART_BASE       UART3_BASE
#define BOARD_PRN_GPIO_PERIPH     SYSCTL_PERIPH_GPIOC
#define BOARD_PRN_GPIO_BASE       GPIO_PORTC_BASE
#define BOARD_PRN_RX_PIN          GPIO_PIN_6
#define BOARD_PRN_TX_PIN          GPIO_PIN_7
#define BOARD_PRN_RX_MUX          GPIO_PC6_U3RX
#define BOARD_PRN_TX_MUX          GPIO_PC7_U3TX
#define BOARD_PRN_BAUD            115200

/* ---- Display: Adafruit 1.8" 160x128 TFT (ST7735R, SPI) ------------------- */
#define BOARD_TFT_SSI_PERIPH      SYSCTL_PERIPH_SSI0
#define BOARD_TFT_SSI_BASE        SSI0_BASE
#define BOARD_TFT_SPI_PERIPH      SYSCTL_PERIPH_GPIOA
#define BOARD_TFT_SPI_BASE        GPIO_PORTA_BASE
#define BOARD_TFT_SCK_PIN         GPIO_PIN_2
#define BOARD_TFT_MOSI_PIN        GPIO_PIN_5
#define BOARD_TFT_SCK_MUX         GPIO_PA2_SSI0CLK
#define BOARD_TFT_MOSI_MUX        GPIO_PA5_SSI0TX
#define BOARD_TFT_CS_PIN          GPIO_PIN_3
#define BOARD_TFT_DC_PIN          GPIO_PIN_4
#define BOARD_TFT_RST_PERIPH      SYSCTL_PERIPH_GPIOB
#define BOARD_TFT_RST_BASE        GPIO_PORTB_BASE
#define BOARD_TFT_RST_PIN         GPIO_PIN_5
#define BOARD_TFT_SPI_HZ          10000000    //10 MHz SPI for the display (max ~15 MHz)

/* ---- Buttons (on-board SW1/SW2) ------------------------------------------ */
#define BOARD_BTN_PERIPH          SYSCTL_PERIPH_GPIOC
#define BOARD_BTN_BASE            GPIO_PORTC_BASE
#define BOARD_BTN_SW1_PIN         GPIO_PIN_4  //PC4 = button 1
#define BOARD_BTN_SW2_PIN         GPIO_PIN_5 //PC5 = button 2

/* ---- LEDs ---------------------------------------------------------------- */
#define BOARD_LED_PERIPH          SYSCTL_PERIPH_GPIOF
#define BOARD_LED_BASE            GPIO_PORTF_BASE
#define BOARD_LED_RED_PIN         GPIO_PIN_1

#endif /* BOARD_H */
