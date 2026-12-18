# Embedded Photo Booth

A stand alone photo booth built on the TI EK-TM4C123GXL LaunchPad for ELEE 3870 Introduction to Microcontrollers at the University of Detroit Mercy, by Elizabeth Cret and Lily Smith.

A camera shows a live picture on a color display, a button press takes a photo, and a thermal printer prints it as a black and white strip and cuts the paper. The whole program fits in the microcontroller's 32 kB of RAM.

## Hardware
| Part | Connection |
|---|---|
| HM01B0 camera | I2C0 for settings, GPIO port E with uDMA for pixels |
| ST7735 1.8 inch display | SSI0 (SPI) |
| MC582H thermal printer | UART3, 115200 baud |
| Two buttons, red LED | GPIO |

## How it fits in 32 kB
- The photo is stored once at 164 x 122, one byte of gray per pixel (20,008 bytes).
- The display and printer images are made one line at a time instead of being stored.
- Dithering keeps only three lines of error (1,986 bytes).
- Total RAM used: 26,718 of 32,768 bytes.

## Code layout
- `main.c` starts the app and runs the main loop
- `app/` live view, buttons, image processing, printing
- `drivers/` camera (hm01b0), display (st7735), printer (mc582h)
- `bsp/` clock, ports, LED, buttons, uDMA setup

Written in C with TivaWare in Code Composer Studio. The TivaWare `driverlib` and `inc` folders come from Texas Instruments and are not included here.
