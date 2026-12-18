/**
 * @file    bsp.c
 * @brief   Board support implementation for the EK-TM4C123GXL.
 */
#include "bsp/bsp.h"
#include "bsp/board.h"

//tivaware includes
#include <stdint.h>
#include <stdbool.h>
#include "driverlib/sysctl.h"
#include "driverlib/gpio.h"
#include "driverlib/adc.h"
#include "driverlib/pwm.h"
#include "driverlib/pin_map.h"
#include "driverlib/udma.h"     // uDMAEnable, uDMAControlBaseSet
#include "inc/hw_sysctl.h"
#include "inc/hw_gpio.h"
#include "inc/hw_pwm.h"
#include "inc/hw_adc.h"
#include "inc/hw_memmap.h"   // for GPIO Port Base
#include "inc/hw_types.h"    // needed for HWREG for locking HW
#include "utils/uartstdio.h"  // UARTprintf


/* ---- Private data ---------------------------------------------------------
 *  the uDMA channel control table (check the datasheet for its size
 * and alignment), and any state you need for button debouncing.          */
#pragma DATA_ALIGN(dmaTable, 1024)
uint8_t dmaTable[1024];      // uDMA table: 1024 bytes, 1024-aligned
bool dmaReady = false;       // true after bsp_udma_init() runs once

/* ---- Private helpers ------------------------------------------------------
 * e.g. button pin setup. Read the GPIO chapter of the datasheet
 * carefully for every pin you pick: some pins need extra steps.          */
/* On-board GPIO definitions */
#define ALL_BTN     (BOARD_BTN_SW1_PIN | BOARD_BTN_SW2_PIN)   // PF4 and PF0
/* ---- Public API ---------------------------------------------------------- */


void bsp_init(void){
    //set system clock to 80 MHz
    SysCtlClockSet(
               (SYSCTL_USE_PLL | SYSCTL_OSC_MAIN | SYSCTL_XTAL_16MHZ
                       | SYSCTL_SYSDIV_2_5));   // 80 MHz, matches BOARD_SYSCLK_HZ

    //enable port C for the buttons
    SysCtlPeripheralEnable(BOARD_BTN_PERIPH);
    while(!SysCtlPeripheralReady(BOARD_BTN_PERIPH))
    {
    }

    //enable port F for the red LED
    SysCtlPeripheralEnable(BOARD_LED_PERIPH);
    while(!SysCtlPeripheralReady(BOARD_LED_PERIPH))
    {
    }

    // Set each of the button GPIO pins as an input with a pull-up.
    GPIOPinTypeGPIOInput(BOARD_BTN_BASE, ALL_BTN);
    GPIOPadConfigSet(BOARD_BTN_BASE, ALL_BTN, GPIO_STRENGTH_2MA,
                     GPIO_PIN_TYPE_STD_WPU);

    //config led as output
    // Enable the GPIO pin for the red LED (PF1)
    GPIOPinTypeGPIOOutput(BOARD_LED_BASE, BOARD_LED_RED_PIN);
}

void bsp_delay_ms(uint32_t ms)
{

    SysCtlDelay((SysCtlClockGet()/3000)*ms);
    (void)ms;
}

void bsp_delay_us(uint32_t us)
{

    SysCtlDelay((SysCtlClockGet()/3000000)*us);
    (void)us;

}

void bsp_udma_init(void)
{
    //only do this the first time it is called
    if(dmaReady == false)
    {
        // enable the uDMA module, wait until it is ready
        SysCtlPeripheralEnable(SYSCTL_PERIPH_UDMA);
        while(!SysCtlPeripheralReady(SYSCTL_PERIPH_UDMA))
        {
        }

        // turn on the uDMA controller
        uDMAEnable();

        // give it the control table
        uDMAControlBaseSet(dmaTable);

        dmaReady = true;
    }
}

/* LED and button functions. */
void bsp_led_on(void){
    GPIOPinWrite(BOARD_LED_BASE, BOARD_LED_RED_PIN, BOARD_LED_RED_PIN);
}

void bsp_led_off(void){
    GPIOPinWrite(BOARD_LED_BASE, BOARD_LED_RED_PIN, 0);
}

//read buttons
uint8_t bsp_buttons_raw(void){
    return GPIOPinRead(BOARD_BTN_BASE, ALL_BTN);
}
/* Debug UART init for UARTprintf(). */
//UART0 on PA0/PA1 goes to the PC over USB
void bsp_uart_init(void){
    //enable port A and UART0, wait until ready
    SysCtlPeripheralEnable(SYSCTL_PERIPH_GPIOA);
    while(!SysCtlPeripheralReady(SYSCTL_PERIPH_GPIOA))
    {
    }
    SysCtlPeripheralEnable(SYSCTL_PERIPH_UART0);
    while(!SysCtlPeripheralReady(SYSCTL_PERIPH_UART0))
    {
    }

    //PA0 = U0RX, PA1 = U0TX
    GPIOPinConfigure(GPIO_PA0_U0RX);
    GPIOPinConfigure(GPIO_PA1_U0TX);
    GPIOPinTypeUART(GPIO_PORTA_BASE, GPIO_PIN_0 | GPIO_PIN_1);

    //115200 baud so UARTprintf() works
    UARTStdioConfig(0, BOARD_DEBUG_UART_BAUD, BOARD_SYSCLK_HZ);
}
