/*
* app.c
* Lily & Elizabeth's Photo Booth
*
* The camera is always shown live on the screen, with two "soft key" labels
* under it (like a gas station pump). The labels sit above the two buttons
* and change as the strip goes along:
*
*              BEFORE a strip                 AFTER the first photo
*  Left        CAPTURE +THANKS                TAKE ANOTHER
*  button      (photo, thank-you on the cut)  (another photo, same strip)
*  Right       PLAIN CAPTURE                  CUT STRIP
*  button      (photo, no thank-you)          (cut, gap at the end)
*
* Every photo: press -> capture -> print.
* The strip always starts with the Lily & Elizabeth title.
* When the strip is cut: the thank-you text (only if "+THANKS" was chosen),
* a few blank rows (the gap at the end of a photo strip), then the cut.
*
* The red LED is on while a photo is printing.
*/
#include <stdint.h>
#include <stdbool.h>
#include "app/app.h"
#include "bsp/bsp.h"
#include "bsp/board.h"
#include "drivers/st7735/st7735.h"
#include "drivers/hm01b0/hm01b0.h"
#include "drivers/mc582h/mc582h.h"


/* ===================== settings ===================== */

//camera picture size
#define CAMERA_WIDTH        164
#define CAMERA_HEIGHT       122

//screen (160 x 128)
#define SCREEN_WIDTH        160
#define SCREEN_HEIGHT       128

//the screen is split in 2 parts: the live view on top, the labels under it
#define BAR_HEIGHT          32                              //rows for the labels
#define BAR_TOP             (SCREEN_HEIGHT - BAR_HEIGHT)    //first row of the labels (96)

//the live view is the whole camera picture, shrunk to fit above the labels
//(164 x 122 -> 129 x 96, same shape, so what you see is what gets printed)
#define PREVIEW_WIDTH       129
#define PREVIEW_HEIGHT      BAR_TOP
#define PREVIEW_LEFT        ((SCREEN_WIDTH - PREVIEW_WIDTH) / 2)    //centered

//which button is which. Swap these two if the labels end up on the wrong sides.
#define LEFT_BUTTON         BOARD_BTN_SW1_PIN
#define RIGHT_BUTTON        BOARD_BTN_SW2_PIN

//label boxes (one above each button)
#define BOX_WIDTH           79
#define BOX_LEFT_X          0
#define BOX_RIGHT_X         (SCREEN_WIDTH - BOX_WIDTH)
#define COLOR_BEFORE        ST7735_RGB(255, 190, 0)     //amber: a strip has not started
#define COLOR_AFTER         ST7735_RGB(0, 170, 255)     //blue: a strip is in progress

//label text: each dot of the 5 x 7 font is drawn TEXT_SCALE_UP / TEXT_SCALE_DOWN screen pixels big.
//3 / 2 = 1.5 pixels per dot (the letters are 7 x 10 pixels). Use 2 / 1 for the bigger size we had before.
#define TEXT_SCALE_UP       3
#define TEXT_SCALE_DOWN     2
#define FONT_COLUMNS        5
#define FONT_ROWS           7
#define TEXT_GAP            1                           //pixels between letters
#define CHAR_ADVANCE        (((FONT_COLUMNS * TEXT_SCALE_UP) / TEXT_SCALE_DOWN) + TEXT_GAP)   //8 pixels per letter
#define TEXT_LINE1          5                           //first label line: rows below BAR_TOP
#define TEXT_LINE2          19                          //second label line

//black and white
#define BLACK               0
#define WHITE               255
#define CUTOFF              128     //darker than this = black dot

//printer
#define PRINTER_DOTS        384     //dots across one printed line
#define DOTS_PER_BYTE       8
#define PRINTER_BYTES       (PRINTER_DOTS / DOTS_PER_BYTE)     //48 bytes per line
#define PRINT_SIZE          2       //the printed photo has 2x the dots of the camera picture
#define PRINT_WIDTH         (CAMERA_WIDTH * PRINT_SIZE)     //328 dots across
#define PRINT_HEIGHT        (CAMERA_HEIGHT * PRINT_SIZE)    //244 lines down
#define LEFT_MARGIN         ((PRINTER_DOTS - PRINT_WIDTH) / 2)  //centers the photo
#define LEFTMOST_DOT        0x80    //bit 7 is the leftmost dot in each byte
#define FEED_LINES          3       //blank rows at the end of the strip, before the cut (the gap)
#define BRIGHTEN            95   //makes the print lighter (0 = no change, bigger = lighter)
#define STRETCH_PERCENT     111      //contrast stretch: 0 = none (flat), 100 = full (darkest = black, brightest = white)
#define PERCENT_TOTAL       100

//smoothing between camera pixels (when the picture is made 2x bigger).
//each new dot is a mix of the 2 nearest camera pixels in each direction:
//the nearer one counts 3 parts and the farther one counts 1 part (out of 4)
#define NEAR_PART           3
#define FAR_PART            1
#define MIX_PARTS           4       //NEAR_PART + FAR_PART

//dithering (Atkinson): each pixel's rounding error is split into 8 parts,
//and 6 of them go to 6 neighbors (1 part each). The other 2 parts are
//dropped on purpose, which keeps light and dark areas clean (fewer stray dots)
#define SHARE_PARTS         8

//buttons
#define STEADY_MS           20      //a button must stay the same this long to count
#define LOCKOUT_MS          1000    //ignore the buttons for 1 s after printing


/* ===================== text that gets printed ===================== */

const char title_text[]  = "Lily & Elizabeth's Photo Booth\nELEE 3870\n";
const char thanks_text[] = "Thanks for visiting the University of Detroit Mercy "
                           "Department of Electrical and Computer Engineering.\n";


/* ===================== global variables ===================== */

bool     photo_taken = false;                   //false = no photo on this strip yet, true = strip in progress
bool     thanks_on_strip = false;               //true = print the thank-you text when the strip is cut

uint8_t  photo[CAMERA_WIDTH * CAMERA_HEIGHT];   //the camera picture, 1 byte per pixel (0-255)
uint16_t screen_line[SCREEN_WIDTH];             //one line in screen colors
uint8_t  printer_line[PRINTER_BYTES];           //one line of printer dots

//dithering errors for this line and the 2 lines below it.
//1 extra spot on the left and 2 on the right, so the neighbors of the edge
//pixels still have a spot (this pixel's spot = col + 1)
#define ERROR_SIZE          (PRINT_WIDTH + 3)
int16_t  error_line0[ERROR_SIZE];               //this line
int16_t  error_line1[ERROR_SIZE];               //1 line down
int16_t  error_line2[ERROR_SIZE];               //2 lines down


/* ===================== font (for the labels) ===================== */

//5 x 7 font. Each letter is 5 bytes, one per column, left to right.
//In each byte bit 0 is the top dot and bit 6 is the bottom dot.
//order: space, 0-9, A-Z, +
#define FONT_GLYPHS         38
const uint8_t font[FONT_GLYPHS][5] =
{
    {0x00,0x00,0x00,0x00,0x00},                                       //space
    {0x3E,0x51,0x49,0x45,0x3E},{0x00,0x42,0x7F,0x40,0x00},            //0 1
    {0x42,0x61,0x51,0x49,0x46},{0x21,0x41,0x45,0x4B,0x31},            //2 3
    {0x18,0x14,0x12,0x7F,0x10},{0x27,0x45,0x45,0x45,0x39},            //4 5
    {0x3C,0x4A,0x49,0x49,0x30},{0x01,0x71,0x09,0x05,0x03},            //6 7
    {0x36,0x49,0x49,0x49,0x36},{0x06,0x49,0x49,0x29,0x1E},            //8 9
    {0x7E,0x11,0x11,0x11,0x7E},{0x7F,0x49,0x49,0x49,0x36},            //A B
    {0x3E,0x41,0x41,0x41,0x22},{0x7F,0x41,0x41,0x22,0x1C},            //C D
    {0x7F,0x49,0x49,0x49,0x41},{0x7F,0x09,0x09,0x09,0x01},            //E F
    {0x3E,0x41,0x49,0x49,0x7A},{0x7F,0x08,0x08,0x08,0x7F},            //G H
    {0x00,0x41,0x7F,0x41,0x00},{0x20,0x40,0x41,0x3F,0x01},            //I J
    {0x7F,0x08,0x14,0x22,0x41},{0x7F,0x40,0x40,0x40,0x40},            //K L
    {0x7F,0x02,0x0C,0x02,0x7F},{0x7F,0x04,0x08,0x10,0x7F},            //M N
    {0x3E,0x41,0x41,0x41,0x3E},{0x7F,0x09,0x09,0x09,0x06},            //O P
    {0x3E,0x41,0x51,0x21,0x5E},{0x7F,0x09,0x19,0x29,0x46},            //Q R
    {0x46,0x49,0x49,0x49,0x31},{0x01,0x01,0x7F,0x01,0x01},            //S T
    {0x3F,0x40,0x40,0x40,0x3F},{0x1F,0x20,0x40,0x20,0x1F},            //U V
    {0x3F,0x40,0x38,0x40,0x3F},{0x63,0x14,0x08,0x14,0x63},            //W X
    {0x07,0x08,0x70,0x08,0x07},{0x61,0x51,0x49,0x45,0x43},            //Y Z
    {0x08,0x08,0x3E,0x08,0x08}                                        //+
};

//which row of the font table a character uses
uint32_t glyph_index(char c)
{
    uint32_t index = 0;                     //space (and anything we do not have)

    if((c >= '0') && (c <= '9'))
    {
        index = 1 + (uint32_t)(c - '0');
    }
    else if((c >= 'A') && (c <= 'Z'))
    {
        index = 11 + (uint32_t)(c - 'A');
    }
    else if(c == '+')
    {
        index = 37;
    }
    return index;
}


/* ===================== buttons ===================== */

//true while the button is held down (it reads 0 when pressed)
bool pressed(uint32_t pin)
{
    return ((bsp_buttons_raw() & pin) == 0);
}

//true ONE time per press
bool button_event(uint32_t pin)
{
    uint32_t ms;

    //1- the button must stay pressed for STEADY_MS, or it was just noise
    for(ms = 0; ms < STEADY_MS; ms++)
    {
        if(!pressed(pin))
        {
            return false;
        }
        bsp_delay_ms(1);
    }

    //2- wait until it stays released for STEADY_MS (start over if it bounces)
    ms = 0;
    while(ms < STEADY_MS)
    {
        if(pressed(pin))
        {
            ms = 0;
        }
        else
        {
            ms++;
        }
        bsp_delay_ms(1);
    }
    return true;
}


/* ===================== labels under the live view ===================== */

//draw a string, left edge at x, top at y, in the label size.
//Each dot is a small box. Its edges are worked out from the dot number, so a 1.5 pixel
//dot comes out 1 pixel wide, then 2, then 1, then 2... and the letter looks even.
void draw_text(uint32_t x, uint32_t y, const char *text, uint16_t color)
{
    uint32_t col;
    uint32_t row;
    uint32_t left;
    uint32_t top;
    uint32_t width;
    uint32_t height;
    const uint8_t *glyph;

    while(*text != '\0')
    {
        glyph = font[glyph_index(*text)];
        for(col = 0; col < FONT_COLUMNS; col++)
        {
            for(row = 0; row < FONT_ROWS; row++)
            {
                if((glyph[col] & (1 << row)) != 0)      //this dot of the letter is lit
                {
                    left   = (col * TEXT_SCALE_UP) / TEXT_SCALE_DOWN;
                    top    = (row * TEXT_SCALE_UP) / TEXT_SCALE_DOWN;
                    width  = (((col + 1) * TEXT_SCALE_UP) / TEXT_SCALE_DOWN) - left;
                    height = (((row + 1) * TEXT_SCALE_UP) / TEXT_SCALE_DOWN) - top;
                    st7735_fill_rect((uint16_t)(x + left), (uint16_t)(y + top),
                                     (uint16_t)width, (uint16_t)height, color);
                }
            }
        }
        x = x + CHAR_ADVANCE;
        text++;
    }
}

//draw a string with its middle at x_center
void draw_text_centered(uint32_t x_center, uint32_t y, const char *text, uint16_t color)
{
    uint32_t length = 0;

    while(text[length] != '\0')
    {
        length++;
    }
    draw_text(x_center - (((length * CHAR_ADVANCE) - TEXT_GAP) / 2), y, text, color);
}

//one label: a colored box with 2 lines of black text
void draw_soft_key(uint32_t box_x, const char *line1, const char *line2, uint16_t color)
{
    st7735_fill_rect(box_x, BAR_TOP, BOX_WIDTH, BAR_HEIGHT, color);
    draw_text_centered(box_x + (BOX_WIDTH / 2), BAR_TOP + TEXT_LINE1, line1, ST7735_BLACK);
    draw_text_centered(box_x + (BOX_WIDTH / 2), BAR_TOP + TEXT_LINE2, line2, ST7735_BLACK);
}

//draw both labels for the current state (only needs to be called when the state changes)
void show_labels(void)
{
    if(photo_taken)
    {
        draw_soft_key(BOX_LEFT_X,  "TAKE", "ANOTHER", COLOR_AFTER);
        draw_soft_key(BOX_RIGHT_X, "CUT",  "STRIP",   COLOR_AFTER);
    }
    else
    {
        draw_soft_key(BOX_LEFT_X,  "CAPTURE", "+THANKS",  COLOR_BEFORE);
        draw_soft_key(BOX_RIGHT_X, "PLAIN",   "CAPTURE",  COLOR_BEFORE);
    }
}


/* ===================== camera and screen ===================== */

//take a picture, try again until it is good
void take_photo(void)
{
    while(hm01b0_capture_rows(0, CAMERA_HEIGHT, photo, sizeof(photo)) != HM01B0_OK)
    {
    }
}

//draw the picture on the screen in gray, shrunk to fit above the labels.
//Each screen pixel copies the camera pixel at the same spot in the picture.
void show_photo(void)
{
    uint32_t row;
    uint32_t col;
    uint8_t  gray;

    st7735_window(PREVIEW_LEFT, 0, PREVIEW_WIDTH, PREVIEW_HEIGHT);

    for(row = 0; row < PREVIEW_HEIGHT; row++)
    {
        for(col = 0; col < PREVIEW_WIDTH; col++)
        {
            gray = photo[(((row * CAMERA_HEIGHT) / PREVIEW_HEIGHT) * CAMERA_WIDTH) +
                         ((col * CAMERA_WIDTH) / PREVIEW_WIDTH)];
            screen_line[col] = ST7735_RGB(gray, gray, gray);   //same R, G, B = gray
        }
        st7735_write_pixels(screen_line, PREVIEW_WIDTH);
    }
    st7735_end();
}

/* ===================== printer ===================== */

//print some text with a blank line under it
void print_text(const char *text)
{
    mc582h_print_text(text);
    mc582h_feed(1);
}

//read one photo pixel, staying inside the picture at the edges
int32_t pixel_at(int32_t row, int32_t col)
{
    if(row < 0)                  { row = 0; }
    if(row >= CAMERA_HEIGHT)     { row = CAMERA_HEIGHT - 1; }
    if(col < 0)                  { col = 0; }
    if(col >= CAMERA_WIDTH)      { col = CAMERA_WIDTH - 1; }
    return photo[(row * CAMERA_WIDTH) + col];
}

//get the gray of one printed dot (print_row 0-243, print_col 0-327).
//The photo is printed 2x bigger, so a dot sits between camera pixels.
//Each dot mixes the camera pixels around it so there are no big blocks.
int32_t smooth_pixel(int32_t print_row, int32_t print_col)
{
    int32_t row_a;      //the camera row above the dot
    int32_t col_a;      //the camera column left of the dot
    int32_t row_near;   //how much the near row counts (the other counts the rest)
    int32_t col_near;
    int32_t top;
    int32_t bottom;

    //1- an even dot is closer to the camera pixel before it, an odd dot to the one after.
    //   a dot that sits on the near side counts NEAR_PART, the other side FAR_PART
    if((print_row % PRINT_SIZE) == 0)
    {
        row_a = (print_row / PRINT_SIZE) - 1;   //near pixel is the one at row_a + 1
        row_near = NEAR_PART;
    }
    else
    {
        row_a = print_row / PRINT_SIZE;         //near pixel is the one at row_a
        row_near = FAR_PART;
    }
    if((print_col % PRINT_SIZE) == 0)
    {
        col_a = (print_col / PRINT_SIZE) - 1;
        col_near = NEAR_PART;
    }
    else
    {
        col_a = print_col / PRINT_SIZE;
        col_near = FAR_PART;
    }

    //2- mix 2 pixels across the top row and 2 across the bottom row
    //   (col_near is how much the RIGHT pixel counts)
    top    = (pixel_at(row_a,     col_a) * (MIX_PARTS - col_near)) + (pixel_at(row_a,     col_a + 1) * col_near);
    bottom = (pixel_at(row_a + 1, col_a) * (MIX_PARTS - col_near)) + (pixel_at(row_a + 1, col_a + 1) * col_near);

    //3- mix the top and bottom (row_near is how much the BOTTOM row counts)
    return ((top * (MIX_PARTS - row_near)) + (bottom * row_near)) / (MIX_PARTS * MIX_PARTS);
}

//start the dithering: find the darkest and brightest pixel, clear the errors
uint8_t darkest;
uint8_t brightest;

void start_dithering(void)
{
    uint32_t i;

    darkest   = WHITE;
    brightest = BLACK;

    //1- find the darkest and brightest pixel (to stretch the contrast)
    for(i = 0; i < sizeof(photo); i++)
    {
        if(photo[i] < darkest)
        {
            darkest = photo[i];
        }
        if(photo[i] > brightest)
        {
            brightest = photo[i];
        }
    }
    if(brightest == darkest)
    {
        brightest = darkest + 1;            //so we never divide by 0
    }

    //2- start with no error
    for(i = 0; i < ERROR_SIZE; i++)
    {
        error_line0[i] = 0;
        error_line1[i] = 0;
        error_line2[i] = 0;
    }
}

//make ONE printer line (48 bytes) for one printed row, with Atkinson dithering.
//This is done one line at a time, right before sending it, so the whole
//328 x 244 picture never has to be stored.
void make_printer_line(uint32_t print_row)
{
    int32_t  col;
    uint32_t i;
    uint32_t dot;
    int32_t  pixel;
    int32_t  stretched;
    int32_t  error;
    int16_t  share;

    //1- start the line with no dots (all white)
    for(i = 0; i < PRINTER_BYTES; i++)
    {
        printer_line[i] = 0;
    }

    //2- one dot at a time
    for(col = 0; col < PRINT_WIDTH; col++)
    {
        //stretch so the darkest pixel = 0 and the brightest = 255, but only
        //part of the way (STRETCH_PERCENT) so the contrast is not too harsh.
        //then make it a little lighter and add the error from earlier dots
        pixel = smooth_pixel(print_row, col);
        stretched = ((pixel - darkest) * WHITE) / (brightest - darkest);
        pixel = ((pixel * (PERCENT_TOTAL - STRETCH_PERCENT)) + (stretched * STRETCH_PERCENT)) / PERCENT_TOTAL;
        pixel = pixel + BRIGHTEN + error_line0[col + 1];

        //round to black or white, and remember how far off we were
        if(pixel < CUTOFF)
        {
            dot = LEFT_MARGIN + col;
            printer_line[dot / DOTS_PER_BYTE] |= (LEFTMOST_DOT >> (dot % DOTS_PER_BYTE));
            error = pixel - BLACK;      //black dot
        }
        else
        {
            error = pixel - WHITE;      //white (no dot)
        }

        //Atkinson: give 1/8 of the error to each of these 6 dots
        //                X   1   1
        //            1   1   1
        //                1
        share = (int16_t)(error / SHARE_PARTS);
        error_line0[col + 2] += share;      //right
        error_line0[col + 3] += share;      //2 right
        error_line1[col]     += share;      //down left
        error_line1[col + 1] += share;      //down
        error_line1[col + 2] += share;      //down right
        error_line2[col + 1] += share;      //2 down
    }

    //3- move the error lines up by one for the next line
    for(i = 0; i < ERROR_SIZE; i++)
    {
        error_line0[i] = error_line1[i];
        error_line1[i] = error_line2[i];
        error_line2[i] = 0;
    }
}

//send the photo to the printer, one line at a time
void print_photo(void)
{
    uint32_t print_row;

    //1- contrast numbers and clear errors
    start_dithering();

    //2- tell the printer a picture is coming (328 x 244 dots)
    mc582h_raster_begin(PRINTER_BYTES, PRINT_HEIGHT);

    //3- make each line and send it right away
    for(print_row = 0; print_row < PRINT_HEIGHT; print_row++)
    {
        make_printer_line(print_row);
        mc582h_write(printer_line, PRINTER_BYTES);
    }

    //4- a blank line under the photo (no cut: more can go on this strip)
    mc582h_feed(1);
}

//take a new photo, freeze it on the screen, and print it
void take_and_print_photo(void)
{
    take_photo();
    show_photo();

    bsp_led_on();               //red LED on while printing
    print_photo();
    bsp_led_off();
}


/* ===================== the photo booth ===================== */

//first photo of a new strip. with_thanks = true: the thank-you gets printed when the strip is cut
void start_strip(bool with_thanks)
{
    thanks_on_strip = with_thanks;

    //1- the title goes first, then the first photo
    print_text(title_text);
    take_and_print_photo();

    //3- the strip has started: the labels change to TAKE ANOTHER / CUT STRIP
    photo_taken = true;
    show_labels();
    bsp_delay_ms(LOCKOUT_MS);
}

//end of the strip: thank-you (if chosen), blank rows for the gap, then cut
void finish_strip(void)
{
    //1- the thank-you text under the last photo (only on a "+THANKS" strip)
    if(thanks_on_strip)
    {
        print_text(thanks_text);
    }

    //2- a few blank rows so the strip has a margin at the end, then cut
    mc582h_feed(FEED_LINES);
    mc582h_cut(0);

    //3- back to the start: the labels change to CAPTURE +THANKS / PLAIN CAPTURE
    photo_taken = false;
    show_labels();
    bsp_delay_ms(LOCKOUT_MS);
}

//set up everything (runs once at power-on)
void app_init(void)
{
    hm01b0_config_t camera;

    //1- board (clock, LED, buttons), screen and printer
    bsp_init();
    st7735_init();
    mc582h_init();

    //2- camera: small size (164 x 122), not flipped
    camera.resolution      = HM01B0_RES_164X122;
    camera.flip_horizontal = false;
    camera.flip_vertical   = false;

    //if the camera does not start, turn the screen red and stop
    if(hm01b0_init(&camera) != HM01B0_OK)
    {
        st7735_fill_rect(0, 0, ST7735_WIDTH, ST7735_HEIGHT, ST7735_RED);
        while(1)
        {
        }
    }

    //3- labels for the start (they stay on the screen until the state changes)
    show_labels();
}

//one pass of the photo booth (main.c runs this over and over)
void app_run(void)
{
    //1- live view
    take_photo();
    show_photo();

    //2- BEFORE a strip: either button takes the first photo
    if(!photo_taken)
    {
        if(button_event(LEFT_BUTTON))
        {
            start_strip(true);              //capture, and print the thank-you when cut
        }
        else if(button_event(RIGHT_BUTTON))
        {
            start_strip(false);             //plain capture, no thank-you
        }
    }
    //3- AFTER the first photo
    else
    {
        if(button_event(LEFT_BUTTON))
        {
            take_and_print_photo();         //another photo on the same strip
            bsp_delay_ms(LOCKOUT_MS);
        }
        else if(button_event(RIGHT_BUTTON))
        {
            finish_strip();
        }
    }
}
