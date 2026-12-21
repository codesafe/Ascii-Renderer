#ifndef ASCII_RASTER_H
#define ASCII_RASTER_H

#include <windows.h>
#include "predef.h"

class AsciiRaster
{
private:
	HANDLE hConsole;
	CHAR_INFO* BackBuffer;
	unsigned char *buffer;	// per-cell luminance

	int WIDTH_SCREEN;
	int HEIGHT_SCREEN;
	int IMAGE_W;		// image area inside the console (keeps aspect ratio)
	int IMAGE_H;
	SMALL_RECT window;	// visible console area

	void setfont();
	void allocbuffers(int w, int h);
	bool syncsize();		// follow the real console window size

public:
	AsciiRaster();
	~AsciiRaster();

	static bool relaunchInConhost();	// true : relaunched, caller should exit
	static bool inWindowsTerminal();

	void init();
	void clearscreen();
	void drawpoint(int x, int y, char symb, int color);
	void resize(unsigned int* source, int sourceWidth, int sourceHeight);
	void render(unsigned int* renderbuffer);

	int getwidth() const { return WIDTH_SCREEN; }
	int getheight() const { return HEIGHT_SCREEN; }
};


#endif