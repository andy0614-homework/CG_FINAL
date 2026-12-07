/************************************************************************
     File:        CallBacks.H

     Author:     
                  Michael Gleicher, gleicher@cs.wisc.edu
     Modifier
                  Yu-Chi Lai, yu-chi@cs.wisc.edu
     
     Comment:     
						Programming Assignment 3 - Trains and Roller Coasters

						The "main file" and entry point for the train project
						this basically opens up the window and starts up the world

	  Note:			this code is meant to serve as both the example solution, 
						as well as the starting point for student projects. 
						Therefore, some (questionable)
						design tradeoffs have been made - please see the 
						ReadMe-Initial.txt file

     Platform:    Visio Studio.Net 2003/2005

*************************************************************************/

#include "stdio.h"
#include <string.h>
#include <stdlib.h>
#include <windows.h>
#include "TrainWindow.H"
#include "TrainView.H"
#include "CallBacks.H"
#include <FL/Fl_Browser.H>
#include <FL/Fl_Value_Slider.H>
#include "AssetPath.H"
#include <string>

// On laptops with two graphics chips these ask the driver for the fast one
// (NVIDIA Optimus / AMD PowerXpress) instead of the one built into the CPU
extern "C" {
	__declspec(dllexport) DWORD NvOptimusEnablement = 1;
	__declspec(dllexport) int AmdPowerXpressRequestHighPerformance = 1;
}

// the font of every text: Sarasa Mono TC Nerd if it is installed or comes
// with the program (assets/fonts/*.ttf|otf|ttc, loaded for this program only,
// no installing needed), otherwise a Chinese font every Windows has
std::string gameFontName = "Microsoft JhengHei";
std::wstring gameFontNameW = L"Microsoft JhengHei";

static int CALLBACK fontFound(const LOGFONTW*, const TEXTMETRICW*, DWORD, LPARAM found)
{
	*(bool*)found = true;
	return 0;
}

static bool fontExists(const wchar_t* name)
{
	HDC dc = GetDC(0);
	LOGFONTW lf = {};
	lf.lfCharSet = DEFAULT_CHARSET;
	wcsncpy_s(lf.lfFaceName, name, LF_FACESIZE - 1);
	bool found = false;
	EnumFontFamiliesExW(dc, &lf, fontFound, (LPARAM)&found, 0);
	ReleaseDC(0, dc);
	return found;
}

static void chooseFont()
{
	// fonts that come with the program
	WIN32_FIND_DATAA fd;
	std::string dir = assetBase() + "/assets/fonts/";
	HANDLE h = FindFirstFileA((dir + "*.*").c_str(), &fd);
	if (h != INVALID_HANDLE_VALUE) {
		do {
			std::string n = fd.cFileName;
			std::string ext = n.size() > 4 ? n.substr(n.size() - 4) : "";
			for (size_t i = 0; i < ext.size(); ++i)
				ext[i] = (char)tolower(ext[i]);
			if (ext == ".ttf" || ext == ".otf" || ext == ".ttc")
				AddFontResourceExA((dir + n).c_str(), FR_PRIVATE, 0);
		} while (FindNextFileA(h, &fd));
		FindClose(h);
	}
	// jf open 粉圓 (justfont, OFL 1.1): a rounded font that suits the game.
	// Its English family name, so the ANSI font calls of FLTK 1.3 find it too
	static const wchar_t* PREFERRED[] = { L"jf-openhuninn-2.1", L"Microsoft JhengHei",
										  L"Microsoft JhengHei UI", L"MingLiU", L"PMingLiU", L"SimSun", L"Arial Unicode MS" };
	for (int i = 0; i < (int)(sizeof(PREFERRED) / sizeof(PREFERRED[0])); ++i)
		if (fontExists(PREFERRED[i])) {
			gameFontNameW = PREFERRED[i];
			char buf[64];
			WideCharToMultiByte(CP_UTF8, 0, PREFERRED[i], -1, buf, sizeof(buf), 0, 0);
			gameFontName = buf;
			return;
		}
}
#include <math.h>
#include <algorithm>

#pragma warning(push)
#pragma warning(disable:4312)
#pragma warning(disable:4311)
#include <Fl/Fl.h>
#pragma warning(pop)


// RollerCoasters --c2test: check the interpolating C2 curve (it must pass
// through the control points, and dragging the curve must move it by exactly
// the mouse movement while it still passes through them). No window.
static int c2Test()
{
	CTrack t;
	t.points.clear();
	for (int i = 0; i < 12; ++i) {
		float a = i * 0.52f;
		t.points.push_back(ControlPoint(Pnt3f(100 * cosf(a) + i * 3, 5 + i % 3, 100 * sinf(a)), Pnt3f(0, 1, 0)));
	}
	t.splineType = SPLINE_C2;
	auto worst = [&t]() {
		t.buildArcTable();
		float w = 0;
		for (size_t i = 0; i < t.points.size(); ++i) {
			Pnt3f d = t.evalPos((float)i) + (-1.0f) * t.points[i].pos;
			w = (std::max)(w, sqrtf(d.x * d.x + d.y * d.y + d.z * d.z));
		}
		return w;
	};
	float e0 = worst();
	float u = 3.4f;
	Pnt3f before = t.evalPos(u);
	t.dragCurve(u, Pnt3f(7, 2, -5));
	float e1 = worst();
	Pnt3f after = t.evalPos(u);
	printf("distance from the control points: %g\n", e0);
	printf("dragged the curve by (7, 2, -5): it moved (%g, %g, %g)\n", after.x - before.x, after.y - before.y, after.z - before.z);
	printf("distance from the control points after the drag: %g\n", e1);
	return (e0 < 1e-2f && e1 < 1e-2f && fabsf(after.x - before.x - 7) < 1e-2f) ? 0 : 1;
}

// Windows display scaling: FLTK 1.3 does not scale, so without this Windows
// stretches the finished window as a picture and everything gets blurry.
// We tell Windows we handle it, then make every widget bigger ourselves.
extern float uiScale;

static void scaleWidget(Fl_Widget* wd, float s)
{
	int X = (int)(wd->x() * s + 0.5f), Y = (int)(wd->y() * s + 0.5f);
	int W = (int)(wd->w() * s + 0.5f), H = (int)(wd->h() * s + 0.5f);
	// the rounded font is a little wider than the old one: 88% of the scaled size
	wd->labelsize((int)(wd->labelsize() * s * 0.88f + 0.5f));
	if (Fl_Browser* b = dynamic_cast<Fl_Browser*>(wd)) b->textsize((int)(b->textsize() * s * 0.88f + 0.5f));
	if (Fl_Value_Slider* v = dynamic_cast<Fl_Value_Slider*>(wd)) v->textsize((int)(v->textsize() * s * 0.88f + 0.5f));
	if (Fl_Group* g = wd->as_group()) {
		// a group would also move its children: set its own box only,
		// scale the children one by one, then remember the new layout
		g->Fl_Widget::resize(X, Y, W, H);
		for (int i = 0; i < g->children(); ++i)
			scaleWidget(g->child(i), s);
		g->init_sizes();
	} else
		wd->resize(X, Y, W, H);
}

static float setupDpi()
{
	SetProcessDPIAware();
	HDC dc = GetDC(0);
	float s = GetDeviceCaps(dc, LOGPIXELSY) / 96.0f;
	ReleaseDC(0, dc);
	return s < 1.0f ? 1.0f : s;
}


// RollerCoasters --selftest: checks the P3 features with numbers (no window)
static int g_fail = 0;
static void check(bool ok, const char* name, const char* detail)
{
	printf("[%s] %s  %s\n", ok ? "PASS" : "FAIL", name, detail);
	if (!ok) ++g_fail;
}
static float dist3(const Pnt3f& a, const Pnt3f& b)
{
	float dx = a.x - b.x, dy = a.y - b.y, dz = a.z - b.z;
	return sqrtf(dx * dx + dy * dy + dz * dz);
}
static float dot3(const Pnt3f& a, const Pnt3f& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }

static int selfTest(TrainWindow& tw)
{
	char buf[256];
	CTrack& t = tw.m_Track;

	// 1. every spline type gives a closed loop
	for (int type = 1; type <= 4; ++type) {
		t.splineType = type;
		t.buildArcTable();
		float n = (float)t.points.size();
		float gap = dist3(t.evalPos(0), t.evalPos(n - 1e-4f));
		snprintf(buf, sizeof(buf), "type %d: end-to-start gap %.4f, length %.1f", type, gap, t.totalLength);
		check(gap < 0.5f, "closed curve", buf);
	}
	t.splineType = SPLINE_BSPLINE;
	t.buildArcTable();

	// 2. arc length: equal steps in s are equal distances; equal steps in u are not
	{
		int N = 400;
		float L = t.totalLength, n = (float)t.points.size();
		double sa = 0, sa2 = 0, su = 0, su2 = 0;
		for (int k = 0; k < N; ++k) {
			float da = dist3(t.frameAtS(L * k / N).pos, t.frameAtS(L * (k + 1) / N).pos);
			float du = dist3(t.evalPos(n * k / N), t.evalPos(n * (k + 1) / N));
			sa += da; sa2 += da * da; su += du; su2 += du * du;
		}
		double ma = sa / N, mu = su / N;
		double cva = sqrt(std::max(0.0, sa2 / N - ma * ma)) / ma, cvu = sqrt(std::max(0.0, su2 / N - mu * mu)) / mu;
		snprintf(buf, sizeof(buf), "step spread: arc length %.1f%%, plain parameter %.1f%%", cva * 100, cvu * 100);
		check(cva < 0.02 && cvu > cva * 3, "arc-length parameterization", buf);
	}

	// 3. the train's frame: orthonormal everywhere, no flips (also on the loop)
	{
		float worstOrtho = 0, worstFlip = 1;
		TrackFrame prev = t.frameAtS(0);
		for (float s = 0.5f; s < t.totalLength; s += 0.5f) {
			TrackFrame f = t.frameAtS(s);
			worstOrtho = std::max(worstOrtho, fabsf(dot3(f.forward, f.up)) + fabsf(dot3(f.forward, f.right)) + fabsf(dot3(f.up, f.right)));
			worstFlip = std::min(worstFlip, dot3(f.up, prev.up));
			prev = f;
		}
		snprintf(buf, sizeof(buf), "max |dot| %.4f, smallest up-to-up turn per 0.5 unit %.3f", worstOrtho, worstFlip);
		check(worstOrtho < 0.01f && worstFlip > 0.8f, "train orientation (loops)", buf);
	}

	// 4. save and load give back the same points
	{
		std::vector<ControlPoint> before = t.points;
		t.writePoints("selftest_track.txt");
		t.readPoints("selftest_track.txt");
		float worst = 0;
		bool same = before.size() == t.points.size();
		for (size_t i = 0; same && i < before.size(); ++i)
			worst = std::max(worst, dist3(before[i].pos, t.points[i].pos));
		remove("selftest_track.txt");
		snprintf(buf, sizeof(buf), "%zu points, largest difference %.5f", t.points.size(), worst);
		check(same && worst < 1e-3f, "save / load", buf);
		t.points = before;
		t.buildArcTable();
	}

	// 5. physics: faster low, slower high (energy conservation)
	{
		tw.physicsButton->value(1);
		tw.arcLength->value(1);
		tw.speed->value(1.0);
		t.trainU = 0;
		std::vector<std::pair<float, float>> hv;		// height, speed
		float s0 = t.uToS(t.trainU);
		for (int k = 0; k < 3000; ++k) {
			tw.advanceTrain(1);
			float s1 = t.uToS(t.trainU);
			float ds = s1 - s0;
			if (ds < -t.totalLength / 2) ds += t.totalLength;
			if (k > 200) hv.push_back(std::make_pair(t.frameAtS(s1).pos.y, ds));
			s0 = s1;
		}
		double mh = 0, mv = 0;
		for (auto& p : hv) { mh += p.first; mv += p.second; }
		mh /= hv.size(); mv /= hv.size();
		double cov = 0, vh = 0, vv = 0;
		for (auto& p : hv) { cov += (p.first - mh) * (p.second - mv); vh += (p.first - mh) * (p.first - mh); vv += (p.second - mv) * (p.second - mv); }
		double r = cov / sqrt(vh * vv + 1e-12);
		float lo = 1e9f, hi = 0;
		for (auto& p : hv) { lo = std::min(lo, p.second); hi = std::max(hi, p.second); }
		snprintf(buf, sizeof(buf), "height-speed correlation %.2f, speed %.2f .. %.2f per step", r, lo, hi);
		check(r < -0.5 && hi > lo * 1.5f, "simple physics", buf);
		tw.physicsButton->value(0);
		t.trainU = 0;
	}

	// 6. adaptive sampling: fewer pieces than uniform sampling
	{
		std::vector<float> us;
		tw.trainView->adaptiveSamples(us);
		int uniform = (int)t.points.size() * 64;
		snprintf(buf, sizeof(buf), "%d adaptive pieces vs %d uniform", (int)us.size() - 1, uniform);
		check(us.size() > 10 && (int)us.size() < uniform / 2, "adaptive sampling", buf);
	}

	// 7. the cars: right spacing, both trucks of every car on the track
	{
		float worstGap = 0, worstOff = 0;
		float s = 100;
		for (int i = 0; i < Renderer::NUM_CARS; ++i) {
			Frame a = Renderer::bogieFrame(t, s, i, 0), b = Renderer::bogieFrame(t, s, i, 1);
			// the trucks are track points by construction: check the car between them
			Frame c = Renderer::carFrame(t, s, i);
			glm::vec3 mid = (a.pos + b.pos) * 0.5f;
			worstOff = std::max(worstOff, glm::length(c.pos - mid));
			if (i > 0) {
				Frame p = Renderer::carFrame(t, s, i - 1);
				worstGap = std::max(worstGap, fabsf(glm::length(p.pos - c.pos) - Renderer::CAR_SPACING));
			}
		}
		snprintf(buf, sizeof(buf), "spacing error %.3f (spacing %.2f), car center off its trucks %.4f", worstGap, Renderer::CAR_SPACING, worstOff);
		check(worstGap < 0.6f && worstOff < 1e-3f, "multiple cars / real wheels", buf);
	}

	// 8. add / delete a control point (the editor buttons)
	{
		size_t n0 = t.points.size();
		tw.trainView->selectedCube = 5;
		addPointCB(nullptr, &tw);
		size_t n1 = t.points.size();
		tw.trainView->selectedCube = 5;
		deletePointCB(nullptr, &tw);
		size_t n2 = t.points.size();
		snprintf(buf, sizeof(buf), "%zu -> add %zu -> delete %zu", n0, n1, n2);
		check(n1 == n0 + 1 && n2 == n0, "add / delete point", buf);
		t.buildArcTable();
	}

	// 9. << and >> move the train back and forth; the speed slider sets the step
	{
		tw.arcLength->value(1);
		tw.physicsButton->value(0);
		tw.speed->value(2.0);
		t.trainU = t.sToU(500);
		float s0 = t.uToS(t.trainU);
		forwCB(nullptr, &tw);
		float s1 = t.uToS(t.trainU);
		backCB(nullptr, &tw);
		float s2 = t.uToS(t.trainU);
		tw.speed->value(1.0);
		tw.advanceTrain(1);
		float d1 = t.uToS(t.trainU) - s2;
		tw.speed->value(3.0);
		float s3 = t.uToS(t.trainU);
		tw.advanceTrain(1);
		float d3 = t.uToS(t.trainU) - s3;
		snprintf(buf, sizeof(buf), ">> moved %.2f, << back to %.2f (from %.2f); step at speed 1: %.2f, at speed 3: %.2f",
		         s1 - s0, s2, s0, d1, d3);
		check(s1 > s0 && fabsf(s2 - s0) < 0.05f && fabsf(d3 - 3 * d1) < 0.05f, "forward / back / speed", buf);
	}

	printf("%s: %d failed\n", g_fail ? "SELFTEST FAILED" : "SELFTEST OK", g_fail);
	return g_fail ? 1 : 0;
}


// --press LABEL: press an editor button (for scripted screenshots)
static Fl_Widget* findButton(Fl_Widget* w, const char* label)
{
	if (w->label() && !strcmp(w->label(), label) && dynamic_cast<Fl_Button*>(w))
		return w;
	if (Fl_Group* g = w->as_group())
		for (int i = 0; i < g->children(); ++i)
			if (Fl_Widget* f = findButton(g->child(i), label))
				return f;
	return nullptr;
}


//========================================================================
// no usable GPU: fall back to Mesa's llvmpipe (OpenGL 4.5 on the CPU)
//
// opengl32.dll and glu32.dll are delay-loaded (see CMakeLists.txt), so
// nothing has loaded OpenGL yet when main() starts. A child process
// (--glcheck) tries the system OpenGL; if it is older than 3.3 (no driver,
// remote desktop, a VM: "GDI Generic 1.1") the mesa\ folder is put in front
// of the DLL search path before the first OpenGL call.
//========================================================================
static int glCheck()
{
	WNDCLASSW wc = {};
	wc.lpfnWndProc = DefWindowProcW;
	wc.hInstance = GetModuleHandleW(nullptr);
	wc.lpszClassName = L"glcheck";
	RegisterClassW(&wc);
	HWND w = CreateWindowW(L"glcheck", L"", WS_OVERLAPPEDWINDOW, 0, 0, 16, 16, nullptr, nullptr, wc.hInstance, nullptr);
	HDC dc = GetDC(w);
	PIXELFORMATDESCRIPTOR pfd = { sizeof(pfd), 1, PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER, PFD_TYPE_RGBA, 32 };
	pfd.cDepthBits = 24;
	int pf = ChoosePixelFormat(dc, &pfd);
	SetPixelFormat(dc, pf, &pfd);
	HGLRC rc = wglCreateContext(dc);
	int ok = 0;
	if (rc && wglMakeCurrent(dc, rc)) {
		// glad's glGetString is not loaded yet: take it from the DLL itself
		typedef const unsigned char* (WINAPI *GetStringFn)(unsigned int);
		GetStringFn getString = (GetStringFn)GetProcAddress(GetModuleHandleW(L"opengl32.dll"), "glGetString");
		const char* v = getString ? (const char*)getString(0x1F02 /* GL_VERSION */) : nullptr;
		int major = 0, minor = 0;
		if (v && sscanf(v, "%d.%d", &major, &minor) == 2)
			ok = (major > 3 || (major == 3 && minor >= 3)) ? 1 : 0;
		printf("system OpenGL: %s (%s)\n", v ? v : "none", ok ? "ok" : "too old");
		wglMakeCurrent(nullptr, nullptr);
		wglDeleteContext(rc);
	}
	ReleaseDC(w, dc);
	DestroyWindow(w);
	return ok ? 0 : 1;
}

static bool systemGLWorks()
{
	wchar_t exe[MAX_PATH * 4];
	GetModuleFileNameW(nullptr, exe, MAX_PATH * 4);
	std::wstring cmd = std::wstring(L"\"") + exe + L"\" --glcheck";
	STARTUPINFOW si = { sizeof(si) };
	si.dwFlags = STARTF_USESHOWWINDOW;
	si.wShowWindow = SW_HIDE;
	PROCESS_INFORMATION pi = {};
	if (!CreateProcessW(nullptr, &cmd[0], nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi))
		return true;		// cannot tell: try the system one
	WaitForSingleObject(pi.hProcess, 15000);
	DWORD code = 1;
	GetExitCodeProcess(pi.hProcess, &code);
	CloseHandle(pi.hProcess);
	CloseHandle(pi.hThread);
	return code == 0;
}

// Software OpenGL: Windows' GDI only takes opengl32.dll from the program's
// own folder (or System32), so Mesa must sit next to the .exe. We make a
// "software" folder beside the .exe with a copy of the program and Mesa's
// two DLLs, and run that copy instead (the copy finds assets, shaders and
// track files in the parent folders).
static std::wstring exePath()
{
	wchar_t exe[MAX_PATH * 4];
	DWORD n = GetModuleFileNameW(nullptr, exe, MAX_PATH * 4);
	return std::wstring(exe, n);
}

static std::wstring folderOf(const std::wstring& p)
{
	size_t s = p.find_last_of(L"\\/");
	return s == std::wstring::npos ? L"." : p.substr(0, s);
}

static bool runningInSoftwareFolder()
{
	std::wstring d = folderOf(exePath());
	return d.size() >= 9 && _wcsicmp(d.c_str() + d.size() - 9, L"\\software") == 0;
}

// returns the exit code of the software copy, or -1 if it could not be started
static int runWithMesa(int argc, char** argv)
{
	std::wstring exe = exePath(), dir = folderOf(exe);
	std::wstring mesa;
	for (std::wstring d = dir; ; ) {
		if (GetFileAttributesW((d + L"\\mesa\\opengl32.dll").c_str()) != INVALID_FILE_ATTRIBUTES) { mesa = d + L"\\mesa"; break; }
		size_t s = d.find_last_of(L"\\/");
		if (s == std::wstring::npos) break;
		d = d.substr(0, s);
	}
	if (mesa.empty()) { printf("no usable OpenGL and no mesa folder found\n"); return -1; }
	std::wstring sw = dir + L"\\software";
	CreateDirectoryW(sw.c_str(), nullptr);
	std::wstring name = exe.substr(dir.size() + 1);
	CopyFileW(exe.c_str(), (sw + L"\\" + name).c_str(), FALSE);
	CopyFileW((mesa + L"\\opengl32.dll").c_str(), (sw + L"\\opengl32.dll").c_str(), FALSE);
	CopyFileW((mesa + L"\\libgallium_wgl.dll").c_str(), (sw + L"\\libgallium_wgl.dll").c_str(), FALSE);
	CopyFileW((dir + L"\\opencv_world341.dll").c_str(), (sw + L"\\opencv_world341.dll").c_str(), FALSE);
	printf("using Mesa llvmpipe (software OpenGL)\n");

	std::wstring cmd = L"\"" + sw + L"\\" + name + L"\"";
	for (int i = 1; i < argc; ++i) {
		int n = MultiByteToWideChar(CP_ACP, 0, argv[i], -1, nullptr, 0);
		std::wstring w(n, 0);
		MultiByteToWideChar(CP_ACP, 0, argv[i], -1, &w[0], n);
		w.resize(n - 1);
		cmd += L" \"" + w + L"\"";
	}
	_wputenv(L"GALLIUM_DRIVER=llvmpipe");
	STARTUPINFOW si = { sizeof(si) };
	PROCESS_INFORMATION pi = {};
	if (!CreateProcessW(nullptr, &cmd[0], nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi))
		return -1;
	WaitForSingleObject(pi.hProcess, INFINITE);
	DWORD code = 0;
	GetExitCodeProcess(pi.hProcess, &code);
	CloseHandle(pi.hProcess);
	CloseHandle(pi.hThread);
	return (int)code;
}

int main(int argc, char** argv)
{
	setvbuf(stdout, nullptr, _IONBF, 0);
	if (argc >= 2 && strcmp(argv[1], "--glcheck") == 0)
		return glCheck();
	if (runningInSoftwareFolder()) {
		// load Mesa's opengl32.dll by its full path before anything else can
		// pull in the system one under the same name
		std::wstring gl = folderOf(exePath()) + L"\\opengl32.dll";
		if (!LoadLibraryW(gl.c_str()))
			printf("cannot load Mesa's opengl32.dll\n");
	}
	{
		bool force = false;
		for (int i = 1; i < argc; ++i)
			if (!strcmp(argv[i], "--software")) force = true;
		bool tests = argc >= 2 && (!strcmp(argv[1], "--selftest") || !strcmp(argv[1], "--c2test"));
		if (!runningInSoftwareFolder() && !tests && (force || !systemGLWorks())) {
			int code = runWithMesa(argc, argv);
			if (code >= 0)
				return code;
		}
	}
	uiScale = setupDpi();
	if (argc >= 2 && strcmp(argv[1], "--c2test") == 0)
		return c2Test();
	printf("CS559 Train Assignment\n");

	// every font FLTK uses (buttons, labels, dialogs) is Sarasa Mono TC Nerd,
	// bold - the "B" in front of the name asks for the bold style
	chooseFont();
	printf("font: %s\n", gameFontName.c_str());
	// Load / Save look for "Track Files/" where the program runs: go to the
	// project folder, wherever it was copied to
	if (!projectBase().empty())
		SetCurrentDirectoryA(projectBase().c_str());
	// every text (buttons, labels, dialogs, HUD) uses the same font, bold
	// ("B" in front of the name). FLTK keeps the pointer, not a copy, so the
	// name must live as long as the program
	static std::string panelFont;
	panelFont = "B" + gameFontName;
	for (Fl_Font f = 0; f < FL_FREE_FONT; ++f)
		Fl::set_font(f, panelFont.c_str());

	TrainWindow tw;
	if (argc >= 2 && strcmp(argv[1], "--selftest") == 0)
		return selfTest(tw);
	if (uiScale > 1.01f) {
		scaleWidget(&tw, uiScale);
		tw.size_range((int)(400 * uiScale), (int)(300 * uiScale));
	}
	// RollerCoasters --camtest <variant> <video.mp4> <ffmpeg.exe> [x y]:
	// record the cameras over the tilting piece (see TrainWindow::startCamTest)
	if (argc >= 5 && strcmp(argv[1], "--camtest") == 0 && argc >= 7)
		tw.position(atoi(argv[5]), atoi(argv[6]));
	// RollerCoasters --demo <video.mp4> <ffmpeg.exe>: record the demo video
	bool demo = argc >= 4 && strcmp(argv[1], "--demo") == 0;
	if (demo)
		tw.resize(30, 30, 1280, 760);
	// --cam world|train|top  --at S  --orbit DIST RX RY  --game  --shot FILE.bmp [FRAMES]
	for (int i = 1; i < argc; ++i) {
		if (!strcmp(argv[i], "--cam") && i + 1 < argc) {
			const char* c = argv[++i];
			tw.worldCam->value(!strcmp(c, "world"));
			tw.trainCam->value(!strcmp(c, "train"));
			tw.topCam->value(!strcmp(c, "top"));
		} else if (!strcmp(argv[i], "--at") && i + 1 < argc) {
			tw.m_Track.buildArcTable();
			tw.m_Track.trainU = tw.m_Track.sToU((float)atof(argv[++i]));
		} else if (!strcmp(argv[i], "--orbit") && i + 3 < argc) {
			tw.trainView->arcball.setup(tw.trainView, 40, (float)atof(argv[i + 1]),
			                            (float)atof(argv[i + 2]), (float)atof(argv[i + 3]), 0);
			i += 3;
		} else if (!strcmp(argv[i], "--game")) {
			tw.setGameMode(true);
		} else if (!strcmp(argv[i], "--run")) {
			tw.runButton->value(1);
		} else if (!strcmp(argv[i], "--water") && i + 1 < argc) {
			const char* m = argv[++i];
			tw.waterSine->value(!strcmp(m, "sine"));
			tw.waterHeight->value(!strcmp(m, "hmap"));
			tw.waterWave->value(!strcmp(m, "wave"));
		} else if (!strcmp(argv[i], "--drop") && i + 2 < argc) {
			tw.trainView->pendingDrops.push_back(glm::vec4((float)atof(argv[i + 1]), (float)atof(argv[i + 2]), 3.0f, -1.2f));
			i += 2;
		} else if (!strcmp(argv[i], "--look") && i + 6 < argc) {
			tw.trainView->fixedLook = true;
			tw.trainView->lookEye = glm::vec3((float)atof(argv[i + 1]), (float)atof(argv[i + 2]), (float)atof(argv[i + 3]));
			tw.trainView->lookAt = glm::vec3((float)atof(argv[i + 4]), (float)atof(argv[i + 5]), (float)atof(argv[i + 6]));
			i += 6;
		} else if (!strcmp(argv[i], "--chase") && i + 3 < argc) {
			tw.trainView->fixedLook = tw.trainView->lookChase = true;
			tw.trainView->lookEye = glm::vec3((float)atof(argv[i + 1]), (float)atof(argv[i + 2]), (float)atof(argv[i + 3]));
			i += 3;
		} else if (!strcmp(argv[i], "--load") && i + 1 < argc) {
			tw.m_Track.readPoints(argv[++i]);
			tw.m_Track.buildArcTable();
		} else if (!strcmp(argv[i], "--dim")) {
			tw.trainView->renderer.dimSun = true;
		} else if (!strcmp(argv[i], "--noterrain")) {
			tw.terrainButton->value(0);
		} else if (!strcmp(argv[i], "--quality") && i + 1 < argc) {
			const char* q = argv[++i];
			tw.qualAuto->value(0);
			tw.qualLow->value(!strcmp(q, "low"));
			tw.qualMed->value(!strcmp(q, "med"));
			tw.qualHigh->value(!strcmp(q, "high"));
		} else if (!strcmp(argv[i], "--skyonly")) {
			tw.waterScene->value(0);
		} else if (!strcmp(argv[i], "--nocaustics")) {
			tw.waterCaustics->value(0);
		} else if (!strcmp(argv[i], "--notour")) {
			tw.trainView->tourStep = -1;
		} else if (!strcmp(argv[i], "--shot") && i + 1 < argc) {
			tw.trainView->shotPath = argv[++i];
			if (i + 1 < argc && argv[i + 1][0] != '-')
				tw.trainView->shotFrames = atoi(argv[++i]);
		}
	}
	tw.show();
	// after the window exists: --select N, --press LABEL (any number), --sketch
	for (int i = 1; i < argc; ++i) {
		if (!strcmp(argv[i], "--select") && i + 1 < argc)
			tw.trainView->selectedCube = atoi(argv[++i]);
		else if (!strcmp(argv[i], "--press") && i + 1 < argc) {
			Fl_Widget* b = findButton(&tw, argv[++i]);
			if (!b) { printf("no button %s\n", argv[i]); continue; }
			Fl_Button* bt = (Fl_Button*)b;
			if (bt->type() == FL_TOGGLE_BUTTON) bt->value(!bt->value());
			b->do_callback();
		} else if (!strcmp(argv[i], "--lookpoint") && i + 4 < argc) {
			// look at control point N from an offset
			int n = atoi(argv[i + 1]);
			if (n >= 0 && n < (int)tw.m_Track.points.size()) {
				Pnt3f c = tw.m_Track.points[n].pos;
				tw.trainView->fixedLook = true;
				tw.trainView->lookAt = glm::vec3(c.x, c.y, c.z);
				tw.trainView->lookEye = glm::vec3(c.x + (float)atof(argv[i + 2]), c.y + (float)atof(argv[i + 3]), c.z + (float)atof(argv[i + 4]));
			}
			i += 4;
		} else if (!strcmp(argv[i], "--lookcrab") && i + 4 < argc) {
			// look at crab N of the game from an offset
			size_t n = (size_t)atoi(argv[i + 1]);
			if (n < tw.m_Game.snowmen.size()) {
				Pnt3f c = tw.m_Game.snowmen[n].pos;
				if (c.y < 0.01f) c.y = Renderer::groundHeight(c.x, c.z);
				c.y += 2;
				tw.trainView->fixedLook = true;
				tw.trainView->lookAt = glm::vec3(c.x, c.y, c.z);
				tw.trainView->lookEye = glm::vec3(c.x + (float)atof(argv[i + 2]), c.y + (float)atof(argv[i + 3]), c.z + (float)atof(argv[i + 4]));
			}
			i += 4;
		} else if (!strcmp(argv[i], "--lookpond") && i + 4 < argc) {
			// look at the fishing spot of house N from an offset
			size_t n = (size_t)atoi(argv[i + 1]);
			if (n < tw.m_Game.houses.size()) {
				Pnt3f c = tw.m_Game.houses[n].pond;
				c.y = Renderer::groundHeight(c.x, c.z);
				tw.trainView->fixedLook = true;
				tw.trainView->lookAt = glm::vec3(c.x, c.y, c.z);
				tw.trainView->lookEye = glm::vec3(c.x + (float)atof(argv[i + 2]), c.y + (float)atof(argv[i + 3]), c.z + (float)atof(argv[i + 4]));
			}
			i += 4;
		} else if (!strcmp(argv[i], "--sketch")) {
			// a wobbly closed stroke, as if drawn with the mouse
			tw.trainView->stroke.clear();
			for (int k = 0; k < 120; ++k) {
				float a = k * 6.2831853f / 120;
				float r = 150 + 40 * sinf(3 * a);
				tw.trainView->stroke.push_back(Pnt3f(r * cosf(a) * 1.6f, 3, r * sinf(a)));
			}
			tw.trainView->finishSketch();
		}
	}
	if (demo)
	{
		if (argc >= 5)
			tw.demoFrames = (int)(30 * atof(argv[4]));
		tw.startDemo(argv[2], argv[3]);
	}
	if (argc >= 5 && strcmp(argv[1], "--camtest") == 0)
		tw.startCamTest(atoi(argv[2]), argv[3], argv[4]);

	Fl::run();

	// the game keeps the mouse inside its view; never leave it stuck there
	ClipCursor(0);
}