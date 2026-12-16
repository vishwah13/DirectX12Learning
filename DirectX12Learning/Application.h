#pragma once
#include "RHI/D3D12Context.h"

class Application
{
public:
	Application(HINSTANCE hInstance, uint32_t width = 1920, uint32_t height = 1080);
	~Application();
	Application(const Application& other) = delete;
	Application& operator=(const Application& other) = delete;

	Application(Application&& other) = delete;
	Application& operator=(Application&& other) = delete;


private:
	int Run(HINSTANCE hInstance,uint32_t width = 1920,uint32_t height = 1080);
	static LRESULT CALLBACK WindowProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
	HWND m_hwnd = nullptr;
	DirectXContext m_dxContext;
};