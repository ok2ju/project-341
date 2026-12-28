#include "app/app.h"

// On Windows this header renames `main` and calls it with UTF-8 arguments. A plain `main` gets them
// in the ANSI code page there, and every path in this project is UTF-8.
#include <SDL3/SDL_main.h>

int main(int argc, char **argv) { return p341::runApp(argc, argv); }
