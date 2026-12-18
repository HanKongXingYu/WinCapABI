// WinCapABI_EXE.cpp by C++20
#include <Windows.h>
#include <iostream>
#include <time.h>
#include "../WinCapABI_Dll/Code.h"

int main()
{
    
    Sleep(500);
    F_GetGraphicsFactory();
    F_PrintTest();

    Sleep(500);
    测试GraphicDevice更新();
    F_PrintTest();

    Sleep(500);
    安全释放DLL资源();
    F_PrintTest();

    Sleep(2000);
    
}

