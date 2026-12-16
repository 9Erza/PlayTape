// Synthetic "game" for capture measurements: a borderless D3D11 flip-model window on the primary monitor
// with a configurable GPU load. It times its own Present calls and draws the frame number into the top-left
// corner, so duplicated and skipped frames can be read back from a recording.
//
//   capture_workload --seconds 45 --warmup 10 --cap 0 --load 200 --out result.json
//   capture_workload --monitor-id        prints the primary monitor's device interface id and exits
//
// Esc or closing the window aborts the run ("aborted": true).
//
// Build (x64 developer prompt):
//   cl /EHsc /std:c++17 /O2 /W4 /DUNICODE /D_UNICODE capture_workload.cpp user32.lib d3d11.lib dxgi.lib d3dcompiler.lib

#include <windows.h>
#include <d3d11.h>
#include <d3dcompiler.h>
#include <dxgi1_5.h>
#include <wrl/client.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <functional>
#include <numeric>
#include <string>
#include <vector>

using Microsoft::WRL::ComPtr;

namespace {

constexpr wchar_t kName[] = L"PlayTapeBench";

const char *kShader = R"(
cbuffer Params : register(b0) { uint frame; uint load; uint2 size; };
float4 vs(uint id : SV_VertexID) : SV_Position {
    return float4(id == 2 ? 3.0 : -1.0, id == 1 ? 3.0 : -1.0, 0.0, 1.0); // clockwise, or it is culled
}
float4 ps(float4 pos : SV_Position) : SV_Target {
    if (pos.x < 256.0 && pos.y < 16.0) {
        float v = (frame >> (uint)(pos.x / 8.0)) & 1u;
        return float4(v, v, v, 1.0);
    }
    float2 q = pos.xy * 0.01 + frame * 0.01;
    float acc = 0.0;
    [loop] for (uint i = 0; i < load; i++)
        acc += sin(q.x * (i + 1) + q.y) * cos(q.y * 0.37 + i);
    float3 c = 0.5 + 0.4 * sin(float3(q.x * 0.3, q.y * 0.3 + 1.3, (q.x + q.y) * 0.2));
    return float4(c + acc / max(load, 1u) * 0.1, 1.0);
}
)";

struct Options {
	double seconds = 45.0;
	double warmup = 10.0;
	double cap = 0.0; // frames per second, 0 = unlimited
	UINT load = 200;
	std::wstring out;
};

struct Frames {
	std::vector<double> intervals_ms;
	uint64_t total = 0;
	uint64_t foreground = 0;
	bool aborted = false;
};

bool g_quit = false;

double now_seconds()
{
	static const double frequency = [] {
		LARGE_INTEGER value;
		QueryPerformanceFrequency(&value);
		return static_cast<double>(value.QuadPart);
	}();
	LARGE_INTEGER value;
	QueryPerformanceCounter(&value);
	return value.QuadPart / frequency;
}

LRESULT CALLBACK window_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
	const bool escape = message == WM_KEYDOWN && wparam == VK_ESCAPE;
	if (escape || message == WM_CLOSE) {
		g_quit = true;
		return 0;
	}
	return DefWindowProcW(window, message, wparam, lparam);
}

Options parse(int argc, wchar_t **argv)
{
	Options options;
	for (int i = 1; i + 1 < argc; i += 2) {
		const std::wstring key = argv[i];
		const wchar_t *value = argv[i + 1];
		if (key == L"--seconds")
			options.seconds = _wtof(value);
		else if (key == L"--warmup")
			options.warmup = _wtof(value);
		else if (key == L"--cap")
			options.cap = _wtof(value);
		else if (key == L"--load")
			options.load = static_cast<UINT>(_wtoi(value));
		else if (key == L"--out")
			options.out = value;
	}
	return options;
}

int print_monitor_id()
{
	DISPLAY_DEVICEW adapter{sizeof(adapter)};
	for (DWORD i = 0; EnumDisplayDevicesW(nullptr, i, &adapter, 0); ++i) {
		DISPLAY_DEVICEW monitor{sizeof(monitor)};
		if ((adapter.StateFlags & DISPLAY_DEVICE_PRIMARY_DEVICE) &&
		    EnumDisplayDevicesW(adapter.DeviceName, 0, &monitor, EDD_GET_DEVICE_INTERFACE_NAME)) {
			wprintf(L"%ls\n", monitor.DeviceID);
			return 0;
		}
	}
	return 1;
}

HWND create_window(int width, int height)
{
	WNDCLASSW window_class{};
	window_class.lpfnWndProc = window_proc;
	window_class.hInstance = GetModuleHandleW(nullptr);
	window_class.hCursor = LoadCursorW(nullptr, IDC_ARROW);
	window_class.lpszClassName = kName;
	RegisterClassW(&window_class);
	HWND window = CreateWindowExW(WS_EX_TOPMOST, kName, kName, WS_POPUP | WS_VISIBLE, 0, 0, width, height, nullptr,
				      nullptr, window_class.hInstance, nullptr);
	if (window)
		SetForegroundWindow(window);
	return window;
}

struct Renderer {
	ComPtr<ID3D11Device> device;
	ComPtr<ID3D11DeviceContext> context;
	ComPtr<IDXGISwapChain1> swap_chain;
	ComPtr<ID3D11RenderTargetView> target;
	ComPtr<ID3D11VertexShader> vertex;
	ComPtr<ID3D11PixelShader> pixel;
	ComPtr<ID3D11Buffer> constants;
	UINT present_flags = 0;
	UINT width = 0;
	UINT height = 0;

	ComPtr<IDXGIFactory5> factory_of_device()
	{
		ComPtr<IDXGIDevice> dxgi_device;
		ComPtr<IDXGIAdapter> adapter;
		ComPtr<IDXGIFactory5> factory;
		if (SUCCEEDED(device.As(&dxgi_device)) && SUCCEEDED(dxgi_device->GetAdapter(&adapter)))
			adapter->GetParent(IID_PPV_ARGS(&factory));
		return factory;
	}

	bool create_swap_chain(HWND window)
	{
		const ComPtr<IDXGIFactory5> factory = factory_of_device();
		if (!factory)
			return false;
		BOOL tearing = FALSE;
		factory->CheckFeatureSupport(DXGI_FEATURE_PRESENT_ALLOW_TEARING, &tearing, sizeof(tearing));
		present_flags = tearing ? DXGI_PRESENT_ALLOW_TEARING : 0;
		DXGI_SWAP_CHAIN_DESC1 desc{};
		desc.Width = width;
		desc.Height = height;
		desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
		desc.SampleDesc.Count = 1;
		desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
		desc.BufferCount = 2;
		desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
		desc.Flags = tearing ? DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING : 0;
		return SUCCEEDED(factory->CreateSwapChainForHwnd(device.Get(), window, &desc, nullptr, nullptr,
								 &swap_chain));
	}

	bool create_shaders()
	{
		ComPtr<ID3DBlob> vs, ps;
		const size_t length = strlen(kShader);
		if (FAILED(D3DCompile(kShader, length, nullptr, nullptr, nullptr, "vs", "vs_5_0", 0, 0, &vs, nullptr)) ||
		    FAILED(D3DCompile(kShader, length, nullptr, nullptr, nullptr, "ps", "ps_5_0", 0, 0, &ps, nullptr)))
			return false;
		D3D11_BUFFER_DESC desc{16, D3D11_USAGE_DEFAULT, D3D11_BIND_CONSTANT_BUFFER};
		return SUCCEEDED(device->CreateVertexShader(vs->GetBufferPointer(), vs->GetBufferSize(), nullptr,
							    &vertex)) &&
		       SUCCEEDED(device->CreatePixelShader(ps->GetBufferPointer(), ps->GetBufferSize(), nullptr,
							   &pixel)) &&
		       SUCCEEDED(device->CreateBuffer(&desc, nullptr, &constants));
	}

	bool create_target()
	{
		ComPtr<ID3D11Texture2D> back_buffer;
		if (FAILED(swap_chain->GetBuffer(0, IID_PPV_ARGS(&back_buffer))))
			return false;
		return SUCCEEDED(device->CreateRenderTargetView(back_buffer.Get(), nullptr, &target));
	}

	bool create(HWND window)
	{
		if (FAILED(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, nullptr, 0,
					     D3D11_SDK_VERSION, &device, nullptr, &context)))
			return false;
		return create_swap_chain(window) && create_shaders() && create_target();
	}

	bool draw(UINT frame, UINT load)
	{
		const UINT params[4] = {frame, load, width, height};
		context->UpdateSubresource(constants.Get(), 0, nullptr, params, 0, 0);
		const D3D11_VIEWPORT viewport{0, 0, static_cast<float>(width), static_cast<float>(height), 0, 1};
		context->OMSetRenderTargets(1, target.GetAddressOf(), nullptr);
		context->RSSetViewports(1, &viewport);
		context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
		context->VSSetShader(vertex.Get(), nullptr, 0);
		context->PSSetShader(pixel.Get(), nullptr, 0);
		context->PSSetConstantBuffers(0, 1, constants.GetAddressOf());
		context->Draw(3, 0);
		return SUCCEEDED(swap_chain->Present(0, present_flags));
	}
};

void wait_until(HANDLE timer, double deadline)
{
	const double remaining = deadline - now_seconds();
	if (timer && remaining > 0.001) {
		LARGE_INTEGER due;
		due.QuadPart = -static_cast<LONGLONG>((remaining - 0.0005) * 1e7);
		SetWaitableTimer(timer, &due, 0, nullptr, nullptr, FALSE);
		WaitForSingleObject(timer, INFINITE);
	}
	while (now_seconds() < deadline)
		YieldProcessor();
}

void pump_messages()
{
	MSG message;
	while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
		TranslateMessage(&message);
		DispatchMessageW(&message);
	}
}

// A recorder that just started may still hold the focus; Windows grants it once the user is idle.
void retry_focus(HWND window, double now, double &next_try)
{
	if (now < next_try || GetForegroundWindow() == window)
		return;
	SetForegroundWindow(window);
	next_try = now + 1.0;
}

// Sleeps until the next frame is due; a late frame does not make the following ones run faster.
void limit_frame_rate(HANDLE timer, double cap, double &deadline)
{
	if (cap <= 0)
		return;
	deadline = (std::max)(deadline + 1.0 / cap, now_seconds() - 1.0 / cap);
	wait_until(timer, deadline);
}

Frames run(Renderer &renderer, HWND window, const Options &options)
{
	Frames frames;
	frames.intervals_ms.reserve(1 << 20);
	HANDLE timer = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION,
					      TIMER_ALL_ACCESS);
	const double start = now_seconds();
	const double measure_from = start + options.warmup;
	const double end = measure_from + options.seconds;
	double previous = start;
	double deadline = start;
	double next_focus = start;
	for (UINT frame = 1; previous < end && !g_quit; ++frame) {
		pump_messages();
		if (previous < measure_from)
			retry_focus(window, previous, next_focus);
		limit_frame_rate(timer, options.cap, deadline);
		if (!renderer.draw(frame, options.load))
			break;
		const double now = now_seconds();
		if (previous >= measure_from) {
			frames.intervals_ms.push_back((now - previous) * 1000.0);
			frames.total++;
			frames.foreground += GetForegroundWindow() == window;
		}
		previous = now;
	}
	frames.aborted = previous < end;
	if (timer)
		CloseHandle(timer);
	return frames;
}

// Frames per second of the slowest `share` of frames (1% low, 0.1% low).
double low_fps(const std::vector<double> &slowest_first, double share)
{
	const size_t count = (std::max)(size_t{1}, static_cast<size_t>(slowest_first.size() * share));
	const double sum = std::accumulate(slowest_first.begin(), slowest_first.begin() + count, 0.0);
	return 1000.0 * count / sum;
}

bool write_result(const Options &options, Frames &frames)
{
	std::vector<double> &sorted = frames.intervals_ms;
	if (sorted.empty())
		return false;
	std::sort(sorted.begin(), sorted.end(), std::greater<double>());
	const double total_ms = std::accumulate(sorted.begin(), sorted.end(), 0.0);
	FILE *file = nullptr;
	if (_wfopen_s(&file, options.out.c_str(), L"wb") != 0)
		return false;
	fprintf(file,
		"{\"frames\": %llu, \"fps\": %.2f, \"low1_fps\": %.2f, \"low01_fps\": %.2f, \"p99_ms\": %.3f, "
		"\"max_ms\": %.3f, \"foreground_share\": %.3f, \"aborted\": %s}\n",
		static_cast<unsigned long long>(frames.total), 1000.0 * sorted.size() / total_ms,
		low_fps(sorted, 0.01), low_fps(sorted, 0.001), sorted[sorted.size() / 100], sorted.front(),
		static_cast<double>(frames.foreground) / frames.total, frames.aborted ? "true" : "false");
	fclose(file);
	return true;
}

} // namespace

int wmain(int argc, wchar_t **argv)
{
	SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
	if (argc == 2 && std::wstring(argv[1]) == L"--monitor-id")
		return print_monitor_id();
	const Options options = parse(argc, argv);
	Renderer renderer;
	renderer.width = GetSystemMetrics(SM_CXSCREEN);
	renderer.height = GetSystemMetrics(SM_CYSCREEN);
	const HWND window = create_window(renderer.width, renderer.height);
	if (!window || !renderer.create(window))
		return 1;
	Frames frames = run(renderer, window, options);
	return write_result(options, frames) && !frames.aborted ? 0 : 2;
}
