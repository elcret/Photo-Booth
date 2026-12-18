/*
 * main.c
 * Runs the photo booth app.
 */
#include <stdint.h>
#include <stdbool.h>
#include "app/app.h"

int main(void)

{
    app_init();         //set up the board, screen, printer and camera once

    while(1)
    {
        app_run();      //live view and buttons, over and over
    }
}
