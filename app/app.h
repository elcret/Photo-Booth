/*
 * app.h
 * Photobooth app: live view, SW1 takes a photo and prints it
 */
#ifndef APP_H
#define APP_H

//set up the board, screen, printer and camera (runs once)
void app_init(void);

//one pass of the photobooth: live view, and print if SW1 is pressed
void app_run(void);

#endif
