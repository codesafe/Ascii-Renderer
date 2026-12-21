#include <windows.h>
#include <iostream>
#include <string>

#include "asciiraster.h"

#define ASCII_TBL_N		71

char gradientTbl2[] = { "$@B%8&WM#*oahkbdpqwmZO0QLCJUYXzcvunxrjft/\\|()1{}[]?-_+~<>i!lI;:,\"^`'. " };
char gradientTbl[] = { 36, 64, 66, 37, 56, 38, 87, 77, 35, 42, 111, 97, 104, 107, 98, 100, 112, 113, 119,
109, 90, 79, 48, 81, 76, 67, 74, 85, 89, 88, 122, 99, 118, 117, 110, 120, 114, 106, 102, 116, 47, 92,
124, 40, 41, 49, 123, 125, 91, 93, 63, 45, 95, 43, 126, 60, 62, 105, 33, 108, 73, 59, 58, 44, 34, 94, 96, 39, 46, 32 };
//ASCIIGRADIENT = ' .:`\'-,;~_!"?c\\^<>|=sr1Jo*(C)utia3zLvey75jST{lx}IfY]qp9n0G62Vk8UXhZ4bgdPEKA$wQm&#HDR@WNBM'


AsciiRaster::AsciiRaster()
{
	hConsole = INVALID_HANDLE_VALUE;
	BackBuffer = nullptr;
	buffer = nullptr;
	WIDTH_SCREEN = 0;
	HEIGHT_SCREEN = 0;
	IMAGE_W = 0;
	IMAGE_H = 0;
}

AsciiRaster::~AsciiRaster()
{
	delete[] BackBuffer;
	delete[] buffer;
	if (hConsole != INVALID_HANDLE_VALUE)
		CloseHandle(hConsole);
}

// 글꼴을 작게 해서 같은 창에 더 많은 글자(= 더 높은 해상도)를 넣는다
// conhost에서만 적용된다. Windows Terminal은 이 API를 무시하므로 Ctrl + - 로 줄이면 된다.
void AsciiRaster::setfont()
{
	CONSOLE_FONT_INFOEX cfi;
	ZeroMemory(&cfi, sizeof(cfi));
	cfi.cbSize = sizeof(cfi);
	cfi.dwFontSize.X = 0;
	cfi.dwFontSize.Y = ASCII_FONT_HEIGHT;
	cfi.FontFamily = FF_DONTCARE;
	cfi.FontWeight = FW_NORMAL;
	wcscpy_s(cfi.FaceName, ASCII_FONT_NAME);
	SetCurrentConsoleFontEx(hConsole, FALSE, &cfi);
}

// Windows Terminal은 WT_SESSION 환경 변수를 자식 프로세스에 넘겨준다
bool AsciiRaster::inWindowsTerminal()
{
	return GetEnvironmentVariable(L"WT_SESSION", NULL, 0) > 0;
}

// Windows Terminal은 글꼴/창 크기 API를 무시하므로, 같은 명령줄로 conhost에서 다시 실행한다
// 자식은 WT_SESSION 없이 시작되므로 다시 재실행되지 않는다
bool AsciiRaster::relaunchInConhost()
{
	if (!inWindowsTerminal())
		return false;

	wchar_t sysdir[MAX_PATH];
	GetSystemDirectory(sysdir, MAX_PATH);

	std::wstring cmd = L"\"";
	cmd += sysdir;
	cmd += L"\\conhost.exe\" ";
	cmd += GetCommandLine();

	SetEnvironmentVariable(L"WT_SESSION", NULL);

	STARTUPINFO si;
	ZeroMemory(&si, sizeof(si));
	si.cb = sizeof(si);
	PROCESS_INFORMATION pi;
	if (!CreateProcess(NULL, &cmd[0], NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi))
		return false;

	CloseHandle(pi.hThread);
	CloseHandle(pi.hProcess);
	return true;
}

void AsciiRaster::init()
{
	// stdout이 리다이렉트되어도 콘솔에 직접 쓰도록 CONOUT$ 사용
	hConsole = CreateFile(L"CONOUT$",
		GENERIC_WRITE | GENERIC_READ,
		FILE_SHARE_READ | FILE_SHARE_WRITE,
		0L, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, 0L);

	// Windows Terminal은 글꼴/창 크기 API를 무시하고 내부 버퍼만 바뀌어 줄이 넘친다.
	// 크기는 건드리지 않고 현재 창 크기를 그대로 쓴다. (Ctrl + - 로 줄이면 해상도가 따라 올라간다)
	if (inWindowsTerminal())
	{
		CONSOLE_CURSOR_INFO cursor = { 1, FALSE };
		SetConsoleCursorInfo(hConsole, &cursor);
		syncsize();
		return;
	}

	setfont();

	// 창을 먼저 최소로 줄여야 버퍼 크기를 자유롭게 바꿀 수 있다
	SMALL_RECT rect = { 0, 0, 1, 1 };
	SetConsoleWindowInfo(hConsole, TRUE, &rect);

	// 현재 글꼴과 모니터 크기로 가능한 최대 창 크기 안에서 목표 크기를 잡는다
	int w = ASCII_XSIZE;
	int h = ASCII_YSIZE;
	COORD largest = GetLargestConsoleWindowSize(hConsole);
	if (largest.X > 0 && w > largest.X) w = largest.X;
	if (largest.Y > 0 && h > largest.Y) h = largest.Y;

	COORD size = { (short)w, (short)h };
	SetConsoleScreenBufferSize(hConsole, size);

	rect.Right = (short)(w - 1);
	rect.Bottom = (short)(h - 1);
	SetConsoleWindowInfo(hConsole, TRUE, &rect);

	CONSOLE_CURSOR_INFO cursor = { 1, FALSE };
	SetConsoleCursorInfo(hConsole, &cursor);

	// 위 설정이 무시되는 환경(Windows Terminal)도 있으므로 실제 크기를 읽어서 쓴다
	syncsize();
}

void AsciiRaster::allocbuffers(int w, int h)
{
	delete[] BackBuffer;
	delete[] buffer;

	WIDTH_SCREEN = w;
	HEIGHT_SCREEN = h;
	BackBuffer = new CHAR_INFO[w * h];

	// 글자 1개 = 가로 1px x 세로 2px 비율로, 콘솔 안에 들어가는 가장 큰 이미지 크기
	// 렌더 해상도보다 크게 잡아도 정보가 늘지 않으므로 ASCII_XSIZE x ASCII_YSIZE가 상한
	IMAGE_W = min(w, ASCII_XSIZE);
	IMAGE_H = (int)((float)IMAGE_W * SCREEN_YSIZE / SCREEN_XSIZE * 0.5f + 0.5f);
	if (IMAGE_H > h)
	{
		IMAGE_H = h;
		IMAGE_W = (int)((float)IMAGE_H * SCREEN_XSIZE / SCREEN_YSIZE * 2.0f + 0.5f);
		IMAGE_W = min(IMAGE_W, w);
	}
	IMAGE_W = max(IMAGE_W, 1);
	IMAGE_H = max(IMAGE_H, 1);

	buffer = new unsigned char[IMAGE_W * IMAGE_H];
	clearscreen();
}

// 콘솔 창 크기가 바뀌었으면(Windows Terminal 줌 등) 버퍼를 다시 잡는다
bool AsciiRaster::syncsize()
{
	CONSOLE_SCREEN_BUFFER_INFO csbi;
	if (!GetConsoleScreenBufferInfo(hConsole, &csbi))
		return false;

	window = csbi.srWindow;
	int w = csbi.srWindow.Right - csbi.srWindow.Left + 1;
	int h = csbi.srWindow.Bottom - csbi.srWindow.Top + 1;
	if (w != WIDTH_SCREEN || h != HEIGHT_SCREEN)
		allocbuffers(w, h);
	return true;
}

void AsciiRaster::clearscreen()
{
	WORD attrib = FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE | FOREGROUND_INTENSITY;
	for (int x = 0; x < WIDTH_SCREEN * HEIGHT_SCREEN; x++)
	{
		BackBuffer[x].Char.UnicodeChar = ' ';
		BackBuffer[x].Attributes = attrib;
	}
}

void AsciiRaster::drawpoint(int x, int y, char symb, int color)
{
	if (y >= HEIGHT_SCREEN || x >= WIDTH_SCREEN || y < 0 || x < 0) return;

	BackBuffer[y * WIDTH_SCREEN + x].Char.UnicodeChar = symb;

	//BackBuffer[pos.y * WIDTH_SCREEN + pos.x].Attributes = FColor | (BColor << 4);

	WORD attrib = FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE | FOREGROUND_INTENSITY;
	BackBuffer[y * WIDTH_SCREEN + x].Attributes = attrib;
}

// 렌더 버퍼 -> 글자 격자 축소 (영역 평균)
// 글자 1칸에 해당하는 픽셀들의 밝기를 평균 낸다.
// 픽셀 하나만 집으면 1px 외곽선이 건너뛰어져 사라지므로 평균을 쓴다.
void AsciiRaster::resize(unsigned int* source, int sourceWidth, int sourceHeight)
{
	for (int cy = 0; cy < IMAGE_H; cy++)
	{
		int sy0 = cy * sourceHeight / IMAGE_H;
		int sy1 = max(sy0 + 1, (cy + 1) * sourceHeight / IMAGE_H);

		for (int cx = 0; cx < IMAGE_W; cx++)
		{
			int sx0 = cx * sourceWidth / IMAGE_W;
			int sx1 = max(sx0 + 1, (cx + 1) * sourceWidth / IMAGE_W);

			float sum = 0.0f;
			for (int y = sy0; y < sy1; y++)
			{
				const unsigned int* row = source + y * sourceWidth;
				for (int x = sx0; x < sx1; x++)
				{
					unsigned int color = row[x];
					sum += 0.299f * UNPACK_R(color) + 0.587f * UNPACK_G(color) + 0.114f * UNPACK_B(color);
				}
			}

			int count = (sy1 - sy0) * (sx1 - sx0);
			buffer[cy * IMAGE_W + cx] = (unsigned char)(sum / count + 0.5f);
		}
	}
}


void AsciiRaster::render(unsigned int* renderbuffer)
{
	syncsize();
	resize(renderbuffer, SCREEN_XSIZE, SCREEN_YSIZE);

	for (int y = 0; y < IMAGE_H; y++)
	{
		for (int x = 0; x < IMAGE_W; x++)
		{
			unsigned char c = buffer[y * IMAGE_W + x];
			int s = (int)((ASCII_TBL_N-1) * (1.f - (float)c / 255.f));

			char symbol = gradientTbl2[s];
			drawpoint(x, y, symbol, 0);
		}
	}

	// 실제 보이는 창 영역(srWindow)에 쓴다
	SMALL_RECT writeArea = window;
	COORD charPosition = { 0,0 };
	COORD bufferSize = { (short)WIDTH_SCREEN, (short)HEIGHT_SCREEN };

	WriteConsoleOutput(hConsole, BackBuffer, bufferSize, charPosition, &writeArea);
}
