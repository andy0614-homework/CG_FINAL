/************************************************************************
     File:        Renderer.cpp

     Comment:     see Renderer.H for the frame pipeline
*************************************************************************/
#define NOMINMAX
#include <windows.h>

#include "Renderer.H"
#include "Track.H"
#include "ControlPoint.H"
#include <functional>

#include <glm/gtc/matrix_transform.hpp>

#pragma warning(push, 0)
#include <opencv2/core.hpp>
#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>
#pragma warning(pop)

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <map>
#include <random>
#include <sstream>

static const float PI = 3.14159265358979f;

//========================================================================
// files next to the .exe (works with non-ASCII folder names)
//========================================================================
static std::wstring exeDir()
{
	wchar_t buf[MAX_PATH * 4];
	DWORD n = GetModuleFileNameW(nullptr, buf, (DWORD)(sizeof(buf) / sizeof(buf[0])));
	std::wstring s(buf, n);
	size_t k = s.find_last_of(L"\\/");
	return k == std::wstring::npos ? L"." : s.substr(0, k);
}

static bool readText(const char* name, std::string& out)
{
	// shaders\ next to the .exe, or next to a parent folder (the software copy)
	std::ifstream f;
	std::wstring dir = exeDir();
	for (int up = 0; up < 3 && !f.is_open(); ++up) {
		std::wstring path = dir + L"\\shaders\\";
		for (const char* p = name; *p; ++p) path += (wchar_t)*p;
		f.open(path.c_str(), std::ios::binary);
		size_t s = dir.find_last_of(L"\\/");
		if (s == std::wstring::npos) break;
		dir = dir.substr(0, s);
	}
	if (!f) {
		printf("ERROR: cannot read shader %s (expected in shaders\\ next to the exe)\n", name);
		return false;
	}
	std::stringstream ss;
	ss << f.rdbuf();
	out = ss.str();
	return true;
}

//========================================================================
// Program
//========================================================================
static GLuint compile(GLenum type, const std::string& src, const char* name)
{
	GLuint s = glCreateShader(type);
	const char* c = src.c_str();
	glShaderSource(s, 1, &c, nullptr);
	glCompileShader(s);
	GLint ok = 0;
	glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
	if (!ok) {
		char log[4096];
		glGetShaderInfoLog(s, sizeof(log), nullptr, log);
		printf("ERROR compiling %s:\n%s\n", name, log);
	}
	return s;
}

bool Program::load(const char* vert, const char* frag, bool compat)
{
	std::string common, vs, fs;
	if (!readText("common.glsl", common) || !readText(vert, vs) || !readText(frag, fs))
		return false;
	const std::string head = compat ? "#version 330 compatibility\n" : "#version 330 core\n";
	GLuint v = compile(GL_VERTEX_SHADER, head + common + vs, vert);
	GLuint f = compile(GL_FRAGMENT_SHADER, head + common + fs, frag);
	id = glCreateProgram();
	glAttachShader(id, v);
	glAttachShader(id, f);
	glBindAttribLocation(id, 0, "aPos");
	glBindAttribLocation(id, 1, "aNormal");
	glBindAttribLocation(id, 2, "aUV");
	glLinkProgram(id);
	glDeleteShader(v);
	glDeleteShader(f);
	GLint ok = 0;
	glGetProgramiv(id, GL_LINK_STATUS, &ok);
	if (!ok) {
		char log[4096];
		glGetProgramInfoLog(id, sizeof(log), nullptr, log);
		printf("ERROR linking %s + %s:\n%s\n", vert, frag, log);
		return false;
	}
	return true;
}

GLint Program::loc(const char* name)
{
	auto it = locs.find(name);
	if (it != locs.end()) return it->second;
	GLint l = glGetUniformLocation(id, name);
	locs[name] = l;
	return l;
}

//========================================================================
// Mesh / MeshBuilder
//========================================================================
void Mesh::upload(const MeshBuilder& b)
{
	if (!vao) {
		glGenVertexArrays(1, &vao);
		glGenBuffers(1, &vbo);
		glGenBuffers(1, &ebo);
	}
	glBindVertexArray(vao);
	glBindBuffer(GL_ARRAY_BUFFER, vbo);
	glBufferData(GL_ARRAY_BUFFER, b.v.size() * sizeof(Vertex), b.v.data(), GL_STATIC_DRAW);
	glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, p));
	glEnableVertexAttribArray(0);
	glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, n));
	glEnableVertexAttribArray(1);
	glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, uv));
	glEnableVertexAttribArray(2);
	glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo);
	glBufferData(GL_ELEMENT_ARRAY_BUFFER, b.idx.size() * sizeof(unsigned), b.idx.data(), GL_STATIC_DRAW);
	glBindVertexArray(0);
	count = (GLsizei)b.idx.size();
}

void Mesh::draw() const
{
	if (!count) return;
	glBindVertexArray(vao);
	glDrawElements(GL_TRIANGLES, count, GL_UNSIGNED_INT, 0);
}

void MeshBuilder::box(const glm::mat4& m, glm::vec3 h)
{
	static const glm::vec3 N[6] = { {1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1} };
	glm::mat3 nm = glm::transpose(glm::inverse(glm::mat3(m)));
	for (int f = 0; f < 6; ++f) {
		glm::vec3 n = N[f];
		glm::vec3 a = std::fabs(n.y) > 0.5f ? glm::vec3(1, 0, 0) : glm::vec3(0, 1, 0);
		glm::vec3 b = glm::cross(n, a);
		unsigned base = (unsigned)v.size();
		const float su[4] = { -1, 1, 1, -1 }, sv[4] = { -1, -1, 1, 1 };
		for (int k = 0; k < 4; ++k) {
			glm::vec3 lp = (n + a * su[k] + b * sv[k]) * h;
			Vertex vx;
			vx.p = glm::vec3(m * glm::vec4(lp, 1));
			vx.n = glm::normalize(nm * n);
			vx.uv = glm::vec2(su[k] * 0.5f + 0.5f, sv[k] * 0.5f + 0.5f) * glm::vec2(glm::length(a * h) * 2, glm::length(b * h) * 2);
			v.push_back(vx);
		}
		// a x b = n, so this order is counter-clockwise seen from outside
		idx.insert(idx.end(), { base, base + 1, base + 2, base, base + 2, base + 3 });
	}
}

void MeshBuilder::cylinder(glm::vec3 a, glm::vec3 b, float r, int sides)
{
	glm::vec3 axis = b - a;
	float len = glm::length(axis);
	if (len < 1e-5f) return;
	glm::vec3 z = axis / len;
	glm::vec3 x = glm::normalize(glm::cross(std::fabs(z.y) < 0.9f ? glm::vec3(0, 1, 0) : glm::vec3(1, 0, 0), z));
	glm::vec3 y = glm::cross(z, x);
	unsigned base = (unsigned)v.size();
	for (int i = 0; i <= sides; ++i) {
		float t = 2 * PI * i / sides;
		glm::vec3 n = x * std::cos(t) + y * std::sin(t);
		v.push_back({ a + n * r, n, glm::vec2((float)i / sides, 0) });
		v.push_back({ b + n * r, n, glm::vec2((float)i / sides, len) });
	}
	for (int i = 0; i < sides; ++i) {
		unsigned k = base + i * 2;
		idx.insert(idx.end(), { k, k + 2, k + 1, k + 1, k + 2, k + 3 });
	}
	// caps
	for (int cap = 0; cap < 2; ++cap) {
		glm::vec3 c = cap ? b : a;
		glm::vec3 n = cap ? z : -z;
		unsigned cb = (unsigned)v.size();
		v.push_back({ c, n, glm::vec2(0.5f) });
		for (int i = 0; i <= sides; ++i) {
			float t = 2 * PI * i / sides;
			glm::vec3 d = x * std::cos(t) + y * std::sin(t);
			v.push_back({ c + d * r, n, glm::vec2(0.5f) + glm::vec2(std::cos(t), std::sin(t)) * 0.5f });
		}
		for (int i = 0; i < sides; ++i) {
			if (cap) idx.insert(idx.end(), { cb, cb + 1 + i, cb + 2 + i });
			else     idx.insert(idx.end(), { cb, cb + 2 + i, cb + 1 + i });
		}
	}
}

void MeshBuilder::tube(const std::vector<glm::vec3>& c, const std::vector<glm::vec3>& right,
                       const std::vector<glm::vec3>& up, float r, int sides)
{
	unsigned base = (unsigned)v.size();
	float len = 0;
	for (size_t k = 0; k < c.size(); ++k) {
		if (k) len += glm::length(c[k] - c[k - 1]);
		for (int i = 0; i <= sides; ++i) {
			float t = 2 * PI * i / sides;
			glm::vec3 n = right[k] * std::cos(t) + up[k] * std::sin(t);
			v.push_back({ c[k] + n * r, n, glm::vec2((float)i / sides, len) });
		}
	}
	unsigned ring = sides + 1;
	for (unsigned k = 0; k + 1 < c.size(); ++k)
		for (int i = 0; i < sides; ++i) {
			unsigned a = base + k * ring + i, b = a + ring;
			idx.insert(idx.end(), { a, a + 1, b, b, a + 1, b + 1 });
		}
}

void MeshBuilder::triangle(glm::vec3 a, glm::vec3 b, glm::vec3 c, glm::vec2 ta, glm::vec2 tb, glm::vec2 tc)
{
	glm::vec3 n = glm::cross(b - a, c - a);
	float l = glm::length(n);
	if (l < 1e-8f) return;
	n /= l;
	unsigned base = (unsigned)v.size();
	v.push_back({ a, n, ta });
	v.push_back({ b, n, tb });
	v.push_back({ c, n, tc });
	idx.insert(idx.end(), { base, base + 1, base + 2 });
}

//========================================================================
// textures: read with OpenCV from memory (paths relative to the project
// folder, which AssetPath makes the working directory)
//========================================================================
static bool readBytes(const std::string& rel, std::vector<unsigned char>& out)
{
	std::ifstream f(rel.c_str(), std::ios::binary);
	if (!f) return false;
	out.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
	return !out.empty();
}

static GLuint loadTexture(const std::string& rel, bool srgb)
{
	std::vector<unsigned char> bytes;
	if (!readBytes(rel, bytes)) {
		printf("missing texture %s\n", rel.c_str());
		return 0;
	}
	cv::Mat img = cv::imdecode(bytes, cv::IMREAD_COLOR);
	if (img.empty()) {
		printf("cannot decode %s\n", rel.c_str());
		return 0;
	}
	GLuint id;
	glGenTextures(1, &id);
	glBindTexture(GL_TEXTURE_2D, id);
	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
	glTexImage2D(GL_TEXTURE_2D, 0, srgb ? GL_SRGB8 : GL_RGB8, img.cols, img.rows, 0, GL_BGR, GL_UNSIGNED_BYTE, img.data);
	glGenerateMipmap(GL_TEXTURE_2D);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
	glTexParameterf(GL_TEXTURE_2D, 0x84FE /* GL_TEXTURE_MAX_ANISOTROPY */, 8.0f);
	glBindTexture(GL_TEXTURE_2D, 0);
	return id;
}

static TexSet loadSet(const std::string& name)
{
	TexSet s;
	std::string base = "assets/textures/" + name;
	s.albedo = loadTexture(base + "_diff_1k.jpg", true);
	s.normal = loadTexture(base + "_nor_gl_1k.jpg", false);
	s.rough = loadTexture(base + "_rough_1k.jpg", false);
	return s;
}

void Renderer::bindTexSet(int unit, const TexSet& s)
{
	glActiveTexture(GL_TEXTURE0 + unit);     glBindTexture(GL_TEXTURE_2D, s.albedo);
	glActiveTexture(GL_TEXTURE0 + unit + 1); glBindTexture(GL_TEXTURE_2D, s.normal);
	glActiveTexture(GL_TEXTURE0 + unit + 2); glBindTexture(GL_TEXTURE_2D, s.rough);
	glActiveTexture(GL_TEXTURE0);
}

static glm::vec3 equirectDir(float u, float v)
{
	float phi = (u - 0.5f) * 2 * PI, th = v * PI;
	return glm::vec3(std::cos(phi) * std::sin(th), std::cos(th), std::sin(phi) * std::sin(th));
}

bool Renderer::loadTextures()
{
	texSand = loadSet("coast_sand_01");
	texDamp = loadSet("damp_sand");
	texGrass = loadSet("grass004");
	texRock = loadSet("rock_boulder_dry");
	texBark = loadSet("palm_tree_bark");
	texPlanks = loadSet("weathered_brown_planks");
	texMetal = loadSet("metal_plate");

	// the sky: an HDR panorama. The sun direction and color come from its
	// brightest pixel; the brightness is scaled to match our sun
	std::vector<unsigned char> bytes;
	const char* hdri = "assets/hdri/kloofendal_38d_partly_cloudy_puresky_2k.hdr";
	if (!readBytes(hdri, bytes)) { printf("missing %s\n", hdri); return false; }
	cv::Mat img = cv::imdecode(bytes, cv::IMREAD_UNCHANGED | cv::IMREAD_ANYDEPTH);
	if (img.empty() || img.type() != CV_32FC3) { printf("cannot decode %s\n", hdri); return false; }

	float best = -1, sum = 0;
	int bx = 0, by = 0, n = 0;
	for (int y = 0; y < img.rows / 2; ++y)
		for (int x = 0; x < img.cols; ++x) {
			const cv::Vec3f& c = img.at<cv::Vec3f>(y, x);          // BGR
			float l = 0.0722f * c[0] + 0.7152f * c[1] + 0.2126f * c[2];
			if (l > best) { best = l; bx = x; by = y; }
			sum += std::min(l, 5.0f);
			++n;
		}
	float avg = sum / std::max(1, n);
	skyScale = 0.6f / std::max(avg, 1e-4f);
	sunDir = glm::normalize(equirectDir((bx + 0.5f) / img.cols, (by + 0.5f) / img.rows));
	const cv::Vec3f& s = img.at<cv::Vec3f>(by, bx);
	glm::vec3 tint(s[2], s[1], s[0]);
	tint /= std::max(tint.r, std::max(tint.g, tint.b));
	sunColor = glm::vec3(8.2f) * glm::mix(glm::vec3(1.0f, 0.93f, 0.82f), tint, 0.5f);
	printf("HDRI: sun elevation %.1f deg, sky scale %.3f\n", std::asin(sunDir.y) * 180 / PI, skyScale);

	glGenTextures(1, &skyTex);
	glBindTexture(GL_TEXTURE_2D, skyTex);
	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB16F, img.cols, img.rows, 0, GL_BGR, GL_FLOAT, img.data);
	glGenerateMipmap(GL_TEXTURE_2D);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	glBindTexture(GL_TEXTURE_2D, 0);
	return true;
}

//========================================================================
// models (.mesh files written by tools/modelprep)
//========================================================================
static GLuint solidTexture(unsigned char r, unsigned char g, unsigned char b, bool srgb)
{
	GLuint id;
	unsigned char px[3] = { r, g, b };
	glGenTextures(1, &id);
	glBindTexture(GL_TEXTURE_2D, id);
	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
	glTexImage2D(GL_TEXTURE_2D, 0, srgb ? GL_SRGB8 : GL_RGB8, 1, 1, 0, GL_RGB, GL_UNSIGNED_BYTE, px);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	glBindTexture(GL_TEXTURE_2D, 0);
	return id;
}

void Renderer::loadModels()
{
	defaultWhite = solidTexture(255, 255, 255, true);
	defaultNormal = solidTexture(128, 128, 255, false);
	static const char* NAMES[MODEL_COUNT] = { "penguin", "crab", "coconut", "hut", "coaster" };
	for (int id = 0; id < MODEL_COUNT; ++id) {
		std::string dir = std::string("assets/models/") + NAMES[id] + "/";
		std::vector<unsigned char> bytes;
		if (!readBytes(dir + NAMES[id] + ".mesh", bytes)) {
			printf("model %s: not there yet (old shape is used)\n", NAMES[id]);
			continue;
		}
		const unsigned char* p = bytes.data();
		const unsigned char* end = p + bytes.size();
		auto take = [&](void* dst, size_t n) { if (p + n > end) return false; memcpy(dst, p, n); p += n; return true; };
		unsigned magic = 0, count = 0;
		if (!take(&magic, 4) || magic != 0x4853454D || !take(&count, 4)) { printf("model %s: bad file\n", NAMES[id]); continue; }
		for (unsigned k = 0; k < count; ++k) {
			unsigned nv, ni, flags;
			float color[4], metal, rough;
			if (!take(&nv, 4) || !take(&ni, 4) || !take(color, 16) || !take(&metal, 4) || !take(&rough, 4) || !take(&flags, 4)) break;
			MeshBuilder b;
			b.v.resize(nv);
			b.idx.resize(ni);
			if (!take(b.v.data(), nv * sizeof(Vertex)) || !take(b.idx.data(), ni * 4)) break;
			ModelPart part;
			part.mesh.upload(b);
			std::string prefix = dir + NAMES[id] + "_" + std::to_string(k);
			part.tex.albedo = (flags & 1) ? loadTexture(prefix + "_albedo.jpg", true) : defaultWhite;
			part.tex.normal = (flags & 2) ? loadTexture(prefix + "_normal.jpg", false) : defaultNormal;
			part.tex.rough = (flags & 4) ? loadTexture(prefix + "_rough.jpg", false) : defaultWhite;
			if (!part.tex.albedo) part.tex.albedo = defaultWhite;
			if (!part.tex.normal) part.tex.normal = defaultNormal;
			if (!part.tex.rough) part.tex.rough = defaultWhite;
			part.mat.texMode = TEX_UV;
			part.mat.texScale = 1.0f;
			part.mat.tint = glm::vec3(color[0], color[1], color[2]);
			part.mat.roughMul = rough;
			part.mat.metal = metal;
			models[id].push_back(std::move(part));
		}
		for (ModelPart& mp : models[id]) mp.mat.tex = &mp.tex;   // after the vector stopped moving
		printf("model %s: %zu parts\n", NAMES[id], models[id].size());
	}
}

//========================================================================
// P4 water: height map frames and the wave equation simulation
//========================================================================
void Renderer::loadHeightMaps()
{
	const int S = 256;      // the 512 px frames are scaled down to save memory
	std::vector<cv::Mat> frames;
	for (int i = 0; i < 1000; ++i) {
		char name[64];
		snprintf(name, sizeof(name), "assets/heightmap/%03d.png", i);
		std::vector<unsigned char> bytes;
		if (!readBytes(name, bytes)) break;
		cv::Mat img = cv::imdecode(bytes, cv::IMREAD_GRAYSCALE);
		if (img.empty()) break;
		cv::Mat small;
		cv::resize(img, small, cv::Size(S, S), 0, 0, cv::INTER_AREA);
		frames.push_back(small);
	}
	hmCount = (int)frames.size();
	if (!hmCount) { printf("no height maps in assets/heightmap\n"); return; }
	glGenTextures(1, &hmArray);
	glBindTexture(GL_TEXTURE_2D_ARRAY, hmArray);
	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
	glTexImage3D(GL_TEXTURE_2D_ARRAY, 0, GL_R8, S, S, hmCount, 0, GL_RED, GL_UNSIGNED_BYTE, nullptr);
	for (int i = 0; i < hmCount; ++i)
		glTexSubImage3D(GL_TEXTURE_2D_ARRAY, 0, 0, 0, i, S, S, 1, GL_RED, GL_UNSIGNED_BYTE, frames[i].data);
	glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_S, GL_REPEAT);
	glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_T, GL_REPEAT);
	glBindTexture(GL_TEXTURE_2D_ARRAY, 0);
	printf("height maps: %d frames\n", hmCount);
}

static const float SIM_HALF = 48.0f * Renderer::LAGOON_SCALE;   // the simulated square, meters

void Renderer::initSimulation()
{
	std::vector<float> zero(SIM_N * SIM_N * 2, 0.0f);
	for (int i = 0; i < 2; ++i) {
		glGenTextures(1, &simTex[i]);
		glBindTexture(GL_TEXTURE_2D, simTex[i]);
		glTexImage2D(GL_TEXTURE_2D, 0, GL_RG32F, SIM_N, SIM_N, 0, GL_RG, GL_FLOAT, zero.data());
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
		glGenFramebuffers(1, &simFbo[i]);
		glBindFramebuffer(GL_FRAMEBUFFER, simFbo[i]);
		glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, simTex[i], 0);
		if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
			printf("ERROR: wave equation framebuffer incomplete\n");
	}
	glBindFramebuffer(GL_FRAMEBUFFER, 0);
	// the shore: cells whose ground is above the water stay at rest
	std::vector<unsigned char> mask(SIM_N * SIM_N);
	for (int z = 0; z < SIM_N; ++z)
		for (int x = 0; x < SIM_N; ++x) {
			float wx = -SIM_HALF + 2 * SIM_HALF * (x + 0.5f) / SIM_N;
			float wz = -SIM_HALF + 2 * SIM_HALF * (z + 0.5f) / SIM_N;
			mask[z * SIM_N + x] = groundHeight(wx, wz) < WATER_LEVEL - 0.05f ? 255 : 0;
		}
	glGenTextures(1, &simMask);
	glBindTexture(GL_TEXTURE_2D, simMask);
	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, SIM_N, SIM_N, 0, GL_RED, GL_UNSIGNED_BYTE, mask.data());
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	glBindTexture(GL_TEXTURE_2D, 0);
}

void Renderer::stepSimulation(const FrameParams& fp)
{
	float dt = simLastTime < 0 ? 0 : fp.time - simLastTime;
	simLastTime = fp.time;
	if (fp.waveMode != 2 || !simTex[0]) return;
	dt = std::min(std::max(dt, 0.0f), 0.1f);

	// drops for this frame: the given ones plus a light rain
	std::vector<glm::vec4> drops = fp.drops;
	simDropClock += dt;
	static std::mt19937 rng(11);
	std::uniform_real_distribution<float> U(-1, 1);
	while (simDropClock > 0.35f) {
		simDropClock -= 0.35f;
		float r = 30.0f * LAGOON_SCALE * std::sqrt(std::abs(U(rng)));
		float a = U(rng) * PI;
		drops.push_back(glm::vec4(r * std::cos(a), r * std::sin(a), 1.2f, -0.12f));
	}

	// fixed steps of 1/120 s; c = 7 m/s on 0.9 m cells: k = (c dt / dx)^2 ~ 0.0045 * ... (stable)
	const float step = 1.0f / 120.0f, dx = 2 * SIM_HALF / SIM_N, c = 7.0f;
	float k = (c * step / dx) * (c * step / dx);
	int steps = std::max(1, std::min(6, (int)std::round(dt / step)));

	sim.use();
	sim.set("uPrev", 0);
	sim.set("uMask", 1);
	sim.set("uK", std::min(k, 0.45f));
	sim.set("uDamp", 0.004f);
	glDisable(GL_DEPTH_TEST);
	glDisable(GL_BLEND);
	glViewport(0, 0, SIM_N, SIM_N);
	glBindVertexArray(emptyVAO);
	glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, simMask);
	for (int s = 0; s < steps; ++s) {
		int n = s == 0 ? (int)std::min<size_t>(drops.size(), 16) : 0;
		sim.set("uNumDrops", n);
		for (int i = 0; i < n; ++i) {
			glm::vec4 d = drops[i];
			char name[32];
			snprintf(name, sizeof(name), "uDrops[%d]", i);
			sim.set(name, glm::vec4((d.x + SIM_HALF) / (2 * SIM_HALF), (d.y + SIM_HALF) / (2 * SIM_HALF),
			                        d.z / (2 * SIM_HALF), d.w));
		}
		int next = 1 - simCur;
		glBindFramebuffer(GL_FRAMEBUFFER, simFbo[next]);
		glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, simTex[simCur]);
		glDrawArrays(GL_TRIANGLES, 0, 3);
		simCur = next;
	}
	glActiveTexture(GL_TEXTURE0);
	glBindFramebuffer(GL_FRAMEBUFFER, 0);
	glEnable(GL_DEPTH_TEST);
	if (getenv("SIMDEBUG")) {
		std::vector<float> px(SIM_N * SIM_N * 2);
		glBindTexture(GL_TEXTURE_2D, simTex[simCur]);
		glGetTexImage(GL_TEXTURE_2D, 0, GL_RG, GL_FLOAT, px.data());
		float lo = 1e9f, hi = -1e9f; int nan = 0;
		for (size_t i = 0; i < px.size(); i += 2) { if (px[i] != px[i]) { ++nan; continue; } lo = std::min(lo, px[i]); hi = std::max(hi, px[i]); }
		printf("sim t=%.2f steps=%d drops=%zu min=%.3f max=%.3f nan=%d\n", fp.time, steps, drops.size(), lo, hi, nan);
	}
}

// textures and uniforms every program that shades water needs:
// height maps on unit 1, wave equation state on unit 2
void Renderer::setWaterUniforms(Program& p, const FrameParams& fp)
{
	p.use();
	p.set("uWaveMode", fp.waveMode);
	p.set("uWaveScale", fp.waveScale);
	p.set("uHM", 1);
	p.set("uHMCount", (float)std::max(1, hmCount));
	p.set("uSim", 2);
	p.set("uSimRect", glm::vec4(-SIM_HALF, -SIM_HALF, 2 * SIM_HALF, 0));
}

void Renderer::addPond(float x, float z, float rx, float rz, float angle, float level)
{
	if (collectPonds)
		ponds.push_back({ x, z, rx, rz, angle, level });
}

void Renderer::drawModel(ModelId id, const glm::mat4& model)
{
	if (models[id].empty() || !curFp) return;
	Program& p = curShadowPass ? shadow : scene;
	p.use();
	for (const ModelPart& mp : models[id])
		drawMesh(p, mp.mesh, mp.mat, model, curShadowPass);
	(curShadowPass ? legacyShadow : legacyScene).use();
}

//========================================================================
// FBO
//========================================================================
void FBO::create(int W, int H, bool depthTexture)
{
	destroy();
	w = W; h = H;
	glGenFramebuffers(1, &fbo);
	glBindFramebuffer(GL_FRAMEBUFFER, fbo);

	glGenTextures(1, &color);
	glBindTexture(GL_TEXTURE_2D, color);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, w, h, 0, GL_RGBA, GL_HALF_FLOAT, nullptr);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, color, 0);

	if (depthTexture) {
		glGenTextures(1, &depth);
		glBindTexture(GL_TEXTURE_2D, depth);
		glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, w, h, 0, GL_DEPTH_COMPONENT, GL_FLOAT, nullptr);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
		glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, depth, 0);
	} else {
		GLuint rb;
		glGenRenderbuffers(1, &rb);
		glBindRenderbuffer(GL_RENDERBUFFER, rb);
		glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, w, h);
		glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, rb);
		depth = 0;
	}
	if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
		printf("ERROR: framebuffer %dx%d incomplete\n", w, h);
	glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void FBO::destroy()
{
	if (color) glDeleteTextures(1, &color);
	if (depth) glDeleteTextures(1, &depth);
	if (fbo) glDeleteFramebuffers(1, &fbo);
	fbo = color = depth = 0;
	w = h = 0;
}

//========================================================================
// terrain
//========================================================================
static float hash2(int x, int z)
{
	unsigned h = (unsigned)x * 374761393u + (unsigned)z * 668265263u;
	h = (h ^ (h >> 13)) * 1274126177u;
	return (float)((h ^ (h >> 16)) & 0xffffff) / 16777215.0f;
}

static float vnoise(float x, float z)
{
	int ix = (int)std::floor(x), iz = (int)std::floor(z);
	float fx = x - ix, fz = z - iz;
	float ux = fx * fx * (3 - 2 * fx), uz = fz * fz * (3 - 2 * fz);
	float a = hash2(ix, iz), b = hash2(ix + 1, iz), c = hash2(ix, iz + 1), d = hash2(ix + 1, iz + 1);
	return (a + (b - a) * ux) + ((c + (d - c) * ux) - (a + (b - a) * ux)) * uz;
}

static float fbm(float x, float z)
{
	float s = 0, a = 0.5f;
	for (int i = 0; i < 4; ++i) {
		s += a * vnoise(x, z);
		x = x * 2.03f + 1.7f;
		z = z * 2.03f + 9.2f;
		a *= 0.5f;
	}
	return s;
}

static float smooth(float e0, float e1, float x)
{
	float t = std::min(1.0f, std::max(0.0f, (x - e0) / (e1 - e0)));
	return t * t * (3 - 2 * t);
}

float Renderer::shoreDistance(float x, float z)
{
	float r = std::sqrt(x * x + z * z);
	float a = std::atan2(z, x);
	float R = LAGOON_SCALE * (34.0f + 3.5f * std::sin(3 * a + 0.5f) + 2.0f * std::sin(5 * a + 1.3f) + 1.2f * std::sin(8 * a + 2.0f));
	return r - R;
}

// the ponds' hollows (see PondSite below)
static float withPonds(float x, float z, float h);

// the terrain: hills (Terrain button) that keep clear of the track
static bool sTerrain = true;
static std::vector<glm::vec3> sTrack;     // track samples every few meters
// the samples sorted into 60 x 60 cells, so a point only looks at its neighbours
static const float CELL = 60.0f;
static std::map<long long, std::vector<glm::vec3>> sCells;
static long long cellKey(int cx, int cz) { return ((long long)cx << 32) ^ (unsigned)cz; }
static void bucketTrack()
{
	sCells.clear();
	for (const glm::vec3& p : sTrack)
		sCells[cellKey((int)std::floor(p.x / CELL), (int)std::floor(p.z / CELL))].push_back(p);
}

float Renderer::groundHeight(float x, float z)
{
	float d = shoreDistance(x, z);
	// lagoon basin: beach slope down to a 4.2 m deep sandy floor
	float h = -4.2f * smooth(1.0f, -14.0f, d) + 0.4f * smooth(-2.0f, 8.0f, d);
	// small sand undulation everywhere
	h += 0.25f * (vnoise(x * 0.15f, z * 0.15f) - 0.5f);

	// far away: a ring of jungle mountains and a volcano on the horizon
	// (always there, so the island never ends in an empty plain)
	float r = std::sqrt(x * x + z * z);
	if (r > 600.0f) {
		float ridge = std::max(0.0f, fbm(x * 0.0025f + 7.0f, z * 0.0025f - 3.0f) - 0.3f);
		h += smooth(600.0f, 880.0f, r) * 190.0f * ridge;
		float vx = x + 760.0f, vz = z + 640.0f;		// the volcano, south-west
		float vd = std::sqrt(vx * vx + vz * vz);
		if (vd < 420.0f) {
			float cone = std::pow(1.0f - vd / 420.0f, 1.6f) * 260.0f;
			float crater = vd < 45.0f ? (45.0f - vd) * 0.9f : 0.0f;
			h += std::max(0.0f, cone - crater);
		}
	}
	if (!sTerrain)
		return withPonds(x, z, h);

	// rolling hills away from the lagoon ...
	float hills = smooth(12.0f, 70.0f, d) * 28.0f * std::max(0.0f, fbm(x * 0.0065f + 3.1f, z * 0.0065f - 1.7f) - 0.28f);
	// ... that never reach the track: below each track point the ground stays
	// 3 units under it, rising at most half as fast as you move away
	// (the same rule as the old project: height = min(rough, min_k[(y_k - 3) + 0.5 max(0, d_k - R)]))
	const float R = 14.0f;
	if (hills <= 0.0f)
		return withPonds(x, z, h);
	float lim = 1e9f;
	int cx = (int)std::floor(x / CELL), cz = (int)std::floor(z / CELL);
	for (int i = -2; i <= 2; ++i)
		for (int j = -2; j <= 2; ++j) {
			auto it = sCells.find(cellKey(cx + i, cz + j));
			if (it == sCells.end()) continue;
			for (const glm::vec3& p : it->second) {
				float dx = x - p.x, dz = z - p.z;
				float l = (p.y - 3.0f) + 0.5f * std::max(0.0f, std::sqrt(dx * dx + dz * dz) - R);
				lim = std::min(lim, l);
			}
		}
	hills = std::max(0.0f, std::min(hills, lim - h));
	return withPonds(x, z, h + hills);
}

// the small ponds of the game: the ground is flattened around each one and
// dips under it, so its water lies level in a hollow
struct PondSite { float x, z, rx, rz, c, s, base; };
static std::vector<PondSite> sPonds;

static float pondShape(const PondSite& p, float x, float z)
{
	float dx = x - p.x, dz = z - p.z;
	float lx = dx * p.c - dz * p.s, lz = dx * p.s + dz * p.c;		// into the pond's frame
	return std::sqrt((lx / p.rx) * (lx / p.rx) + (lz / p.rz) * (lz / p.rz));
}

static float withPonds(float x, float z, float h)
{
	for (const PondSite& p : sPonds) {
		float d = pondShape(p, x, z);
		if (d > 1.6f) continue;
		h = h + (p.base - h) * smooth(1.6f, 1.1f, d);		// level ground around it
		h -= 1.4f * smooth(1.0f, 0.55f, d);					// the hollow
	}
	return h;
}

// is (x, z) at least `gap` away from the track (for placing trees)?
static bool clearOfTrack(float x, float z, float gap)
{
	for (const glm::vec3& p : sTrack)
		if ((x - p.x) * (x - p.x) + (z - p.z) * (z - p.z) < gap * gap)
			return false;
	return true;
}

//========================================================================
// placement of cars and bogies along the track
//========================================================================
Frame toFrame(const TrackFrame& f)
{
	Frame g;
	g.pos = glm::vec3(f.pos.x, f.pos.y, f.pos.z);
	g.fwd = glm::vec3(f.forward.x, f.forward.y, f.forward.z);
	g.up = glm::vec3(f.up.x, f.up.y, f.up.z);
	g.right = glm::vec3(f.right.x, f.right.y, f.right.z);
	return g;
}

size_t Renderer::shapeHash(const CTrack& t)
{
	size_t h = std::hash<int>()(t.splineType) ^ (t.points.size() * 0x9e3779b9u);
	for (const ControlPoint& cp : t.points) {
		const float v[6] = { cp.pos.x, cp.pos.y, cp.pos.z, cp.orient.x, cp.orient.y, cp.orient.z };
		for (float f : v) h = h * 1000003u ^ std::hash<float>()(f);
	}
	return h;
}

Frame Renderer::bogieFrame(const CTrack& t, float s, int i, int end)
{
	float sc = s - i * CAR_SPACING;
	return toFrame(t.frameAtS(sc + (end == 0 ? 1.05f : -1.05f) * TRAIN_SCALE));
}

Frame Renderer::carFrame(const CTrack& t, float s, int i)
{
	Frame a = bogieFrame(t, s, i, 0), b = bogieFrame(t, s, i, 1);
	Frame f;
	f.pos = (a.pos + b.pos) * 0.5f;
	glm::vec3 d = a.pos - b.pos;
	f.fwd = glm::length(d) > 1e-4f ? glm::normalize(d) : a.fwd;
	glm::vec3 up = a.up + b.up;
	f.right = glm::normalize(glm::cross(f.fwd, up));
	f.up = glm::cross(f.right, f.fwd);
	return f;
}

glm::mat4 Renderer::frameMatrix(const Frame& f)
{
	glm::mat4 m(1);
	m[0] = glm::vec4(f.right, 0);
	m[1] = glm::vec4(f.up, 0);
	m[2] = glm::vec4(f.fwd, 0);
	m[3] = glm::vec4(f.pos, 1);
	return m;
}

//========================================================================
// static geometry: ground, water grid, scenery, train parts
//========================================================================
static void addPalm(MeshBuilder& bark, MeshBuilder& leaf, glm::vec3 base, float height, glm::vec3 lean, std::mt19937& rng)
{
	std::uniform_real_distribution<float> U(0, 1);
	// trunk: a curved, tapering tube
	const int SEG = 16;
	std::vector<glm::vec3> c, rt, up;
	for (int k = 0; k <= SEG; ++k) {
		float t = (float)k / SEG;
		c.push_back(base + glm::vec3(0, height * t, 0) + lean * (height * 0.28f * t * t));
	}
	for (int k = 0; k <= SEG; ++k) {
		glm::vec3 tan = glm::normalize(c[std::min(k + 1, SEG)] - c[std::max(k - 1, 0)]);
		glm::vec3 r = glm::normalize(glm::cross(tan, glm::vec3(1, 0, 0)));
		rt.push_back(r);
		up.push_back(glm::cross(r, tan));
	}
	// tube with varying radius: build ring by ring
	for (int k = 0; k <= SEG; ++k) {
		float t = (float)k / SEG;
		float r = 0.34f - 0.16f * t + 0.06f * std::exp(-t * 18.0f);
		unsigned base0 = (unsigned)bark.v.size();
		const int S = 10;
		for (int i = 0; i <= S; ++i) {
			float a = 2 * PI * i / S;
			glm::vec3 n = rt[k] * std::cos(a) + up[k] * std::sin(a);
			bark.v.push_back({ c[k] + n * r, n, glm::vec2((float)i / S, height * t) });
		}
		if (k > 0)
			for (int i = 0; i < S; ++i) {
				unsigned a = base0 - (S + 1) + i, b = base0 + i;
				bark.idx.insert(bark.idx.end(), { a, a + 1, b, b, a + 1, b + 1 });
			}
	}
	// fronds: drooping spines with V-shaped leaflets on both sides
	glm::vec3 top = c.back();
	int fronds = 11 + (int)(U(rng) * 4);
	for (int f = 0; f < fronds; ++f) {
		float az = 2 * PI * f / fronds + U(rng) * 0.4f;
		float el = 0.55f - U(rng) * 0.75f;
		float L = 3.8f + U(rng) * 1.6f;
		glm::vec3 hdir(std::cos(az), 0, std::sin(az));
		const int N = 14;
		std::vector<glm::vec3> sp;
		for (int j = 0; j <= N; ++j) {
			float s = (float)j / N;
			float y = std::sin(el) * L * s - 0.55f * L * s * s;
			sp.push_back(top + hdir * (std::cos(el) * L * s) + glm::vec3(0, y, 0));
		}
		for (int j = 0; j < N; ++j) {
			float s = (float)(j + 0.5f) / N;
			glm::vec3 tan = glm::normalize(sp[j + 1] - sp[j]);
			glm::vec3 side = glm::normalize(glm::cross(tan, glm::vec3(0, 1, 0)));
			float w = 0.15f + 1.05f * std::sin(PI * std::min(1.0f, s * 1.1f));
			for (int sgn = -1; sgn <= 1; sgn += 2) {
				glm::vec3 tip = sp[j] + side * (w * sgn) + glm::vec3(0, -0.45f * w, 0) + tan * (0.35f * w);
				leaf.triangle(sp[j], sp[j + 1], tip, glm::vec2(0, s), glm::vec2(0, s), glm::vec2(1, s));
			}
		}
	}
}

static void addRock(MeshBuilder& b, glm::vec3 center, glm::vec3 scale, int seed)
{
	const int ST = 10, SL = 14;
	unsigned base = (unsigned)b.v.size();
	std::vector<glm::vec3> pos;
	for (int i = 0; i <= ST; ++i) {
		float th = PI * i / ST;
		for (int j = 0; j <= SL; ++j) {
			float ph = 2 * PI * (j % SL) / SL;
			glm::vec3 d(std::sin(th) * std::cos(ph), std::cos(th), std::sin(th) * std::sin(ph));
			float n = fbm(d.x * 2.2f + seed * 3.1f, d.z * 2.2f + d.y * 1.7f + seed);
			float r = 0.75f + 0.5f * n;
			pos.push_back(center + d * r * scale);
		}
	}
	for (int i = 0; i <= ST; ++i)
		for (int j = 0; j <= SL; ++j) {
			// normal from neighbors
			glm::vec3 p = pos[i * (SL + 1) + j];
			glm::vec3 a = pos[std::min(i + 1, ST) * (SL + 1) + j] - pos[std::max(i - 1, 0) * (SL + 1) + j];
			glm::vec3 c = pos[i * (SL + 1) + (j + 1) % (SL + 1)] - pos[i * (SL + 1) + (j + SL) % (SL + 1)];
			glm::vec3 n = glm::cross(c, a);
			if (glm::length(n) < 1e-6f || i == 0 || i == ST) n = p - center;
			n = glm::normalize(n);
			if (glm::dot(n, p - center) < 0) n = -n;
			b.v.push_back({ p, n, glm::vec2((float)j / SL, (float)i / ST) });
		}
	for (int i = 0; i < ST; ++i)
		for (int j = 0; j < SL; ++j) {
			unsigned a = base + i * (SL + 1) + j, c = a + SL + 1;
			b.idx.insert(b.idx.end(), { a, c, a + 1, a + 1, c, c + 1 });
		}
}

void Renderer::buildGround()
{
	MeshBuilder b;
	// ---- ground: grid that is fine near the lagoon and coarse far away
	{
		const int N = 260;
		auto coord = [](int i) {
			float a = (float)std::abs(i);
			float v = 0.8f * a + 0.0655f * std::max(0.0f, a - 150.0f) * std::max(0.0f, a - 150.0f);
			return i < 0 ? -v : v;
		};
		const int W = 2 * N + 1;
		// heights once per grid point, normals from the neighbours
		std::vector<float> H(W * W), C(W);
		for (int i = 0; i < W; ++i) C[i] = coord(i - N);
		for (int iz = 0; iz < W; ++iz)
			for (int ix = 0; ix < W; ++ix)
				H[iz * W + ix] = groundHeight(C[ix], C[iz]);
		b.v.reserve(W * W);
		for (int iz = 0; iz < W; ++iz)
			for (int ix = 0; ix < W; ++ix) {
				int x0 = std::max(ix - 1, 0), x1 = std::min(ix + 1, W - 1);
				int z0 = std::max(iz - 1, 0), z1 = std::min(iz + 1, W - 1);
				float dhx = (H[iz * W + x1] - H[iz * W + x0]) / (C[x1] - C[x0]);
				float dhz = (H[z1 * W + ix] - H[z0 * W + ix]) / (C[z1] - C[z0]);
				glm::vec3 n = glm::normalize(glm::vec3(-dhx, 1.0f, -dhz));
				float x = C[ix], z = C[iz];
				b.v.push_back({ glm::vec3(x, H[iz * W + ix], z), n, glm::vec2(shoreDistance(x, z), 0) });
			}
		for (int z = 0; z < W - 1; ++z)
			for (int x = 0; x < W - 1; ++x) {
				unsigned a = z * W + x, c = a + W;
				b.idx.insert(b.idx.end(), { a, c, a + 1, a + 1, c, c + 1 });
			}
		ground.upload(b);
		b.clear();
	}

}

void Renderer::buildScenery()
{
	// ---- scenery: palms around the lagoon, rocks at the shore
	{
		std::mt19937 rng(7);
		std::uniform_real_distribution<float> U(0, 1);
		MeshBuilder bark, leaf, rock;
		int placed = 0;
		for (int tries = 0; tries < 2000 && placed < 60; ++tries) {
			float a = U(rng) * 2 * PI;
			float r = 38 * LAGOON_SCALE + U(rng) * 40;
			float x = r * std::cos(a), z = r * std::sin(a);
			float d = shoreDistance(x, z);
			if (d < 3.0f || d > 34.0f) continue;
			glm::vec3 base(x, groundHeight(x, z) - 0.3f, z);
			glm::vec3 toWater = glm::normalize(glm::vec3(-x, 0, -z));
			glm::vec3 lean = glm::normalize(toWater + glm::vec3(U(rng) - 0.5f, 0, U(rng) - 0.5f)) * (0.4f + U(rng) * 0.8f);
			addPalm(bark, leaf, base, 8.0f + U(rng) * 5.0f, lean, rng);
			++placed;
		}
		for (int k = 0; k < 70; ++k) {
			float a = U(rng) * 2 * PI;
			float r = 22 * LAGOON_SCALE + U(rng) * 30 * LAGOON_SCALE;
			float x = r * std::cos(a), z = r * std::sin(a);
			float d = shoreDistance(x, z);
			if (d < -9.0f || d > 6.0f) { --k; continue; }
			float s = 0.5f + U(rng) * 1.6f;
			glm::vec3 c(x, groundHeight(x, z) - s * 0.25f, z);
			addRock(rock, c, glm::vec3(s * (1.0f + U(rng)), s * (0.5f + U(rng) * 0.5f), s * (1.0f + U(rng))), k);
		}
		// more palms all over the island (not on the track, not in the lagoon)
		for (int tries = 0, n = 0; tries < 4000 && n < 140; ++tries) {
			float x = (U(rng) * 2 - 1) * 480.0f, z = (U(rng) * 2 - 1) * 260.0f;
			if (shoreDistance(x, z) < 20.0f || !clearOfTrack(x, z, 12.0f)) continue;
			bool inPond = false;
			for (const PondSite& p : sPonds) if (pondShape(p, x, z) < 1.8f) inPond = true;
			if (inPond) continue;
			glm::vec3 base(x, groundHeight(x, z) - 0.3f, z);
			glm::vec3 lean = glm::normalize(glm::vec3(U(rng) - 0.5f, 0, U(rng) - 0.5f)) * (0.3f + U(rng) * 0.6f);
			addPalm(bark, leaf, base, 9.0f + U(rng) * 6.0f, lean, rng);
			++n;
		}
		// grass: tufts of 4 thin blades in a band around the lagoon (uv.y: 0 root, 1 tip)
		MeshBuilder gb;
		for (int k = 0, n = 0; k < 300000 && n < 16000; ++k) {
			float x = (U(rng) * 2 - 1) * 200.0f, z = (U(rng) * 2 - 1) * 200.0f;
			float d = shoreDistance(x, z);
			if (d < 6.0f || d > 40.0f) continue;
			if (U(rng) > smooth(6.0f, 12.0f, d) * (1.0f - smooth(30.0f, 40.0f, d)) || !clearOfTrack(x, z, 3.0f)) continue;
			float y = groundHeight(x, z);
			for (int b = 0; b < 4; ++b) {
				float a = U(rng) * 2 * PI, h = 0.5f + U(rng) * 0.6f, w = 0.05f + U(rng) * 0.04f;
				glm::vec3 side(std::cos(a) * w, 0, std::sin(a) * w);
				glm::vec3 lean(std::sin(a) * h * 0.35f * U(rng), 0, -std::cos(a) * h * 0.35f * U(rng));
				glm::vec3 root(x + (U(rng) - 0.5f) * 0.4f, y - 0.05f, z + (U(rng) - 0.5f) * 0.4f);
				unsigned base = (unsigned)gb.v.size();
				gb.v.push_back({ root - side, glm::vec3(0, 1, 0), glm::vec2(0, 0) });
				gb.v.push_back({ root + side, glm::vec3(0, 1, 0), glm::vec2(1, 0) });
				gb.v.push_back({ root + glm::vec3(0, h, 0) + lean, glm::vec3(0, 1, 0), glm::vec2(0.5f, 1) });
				gb.idx.insert(gb.idx.end(), { base, base + 1, base + 2 });
			}
			++n;
		}
		grass.upload(gb);
		palmBark.upload(bark);
		palmLeaf.upload(leaf);
		rocks.upload(rock);
	}

}

// rebuild the ground (and what stands on it) when the Terrain button or the
// track changed; while a control point is being dragged wait until it rests
void Renderer::updateTerrain(bool on, const CTrack& track, float time)
{
	size_t key = on ? (shapeHash(track) ^ 0x5bd1e995u) : 1;
	if (key == terrainKey)
		return;
	bool toggled = on != sTerrain;
	if (key != pendingTerrainKey) {
		pendingTerrainKey = key;
		pendingTerrainTime = time;
		if (!toggled && terrainKey != 0)
			return;
	} else if (!toggled && time - pendingTerrainTime < 0.4f)
		return;

	sTerrain = on;
	sTrack.clear();
	float L = track.totalLength;
	for (float s = 0; s < L; s += 5.0f) {
		TrackFrame f = track.frameAtS(s);
		sTrack.push_back(glm::vec3(f.pos.x, f.pos.y, f.pos.z));
	}
	bucketTrack();
	buildGround();
	buildScenery();
	trackHash = 0;			// the supports go down to the new ground
	terrainKey = key;
}

void Renderer::buildStatic()
{
	MeshBuilder b;

	buildGround();

	// ---- water grid (flat, displaced in the vertex shader)
	{
		const int N = 384;
		const float H = 48.0f * LAGOON_SCALE;
		for (int z = 0; z <= N; ++z)
			for (int x = 0; x <= N; ++x) {
				float px = -H + 2 * H * x / N, pz = -H + 2 * H * z / N;
				b.v.push_back({ glm::vec3(px, 0, pz), glm::vec3(0, 1, 0), glm::vec2((float)x / N, (float)z / N) });
			}
		for (int z = 0; z < N; ++z)
			for (int x = 0; x < N; ++x) {
				unsigned a = z * (N + 1) + x, c = a + N + 1;
				b.idx.insert(b.idx.end(), { a, c, a + 1, a + 1, c, c + 1 });
			}
		waterGrid.upload(b);
		b.clear();
	}

	// ---- a unit disc (polar grid) for the small ponds
	{
		const int RINGS = 14, SEGS = 48;
		b.v.push_back({ glm::vec3(0), glm::vec3(0, 1, 0), glm::vec2(0) });
		for (int i = 1; i <= RINGS; ++i)
			for (int j = 0; j < SEGS; ++j) {
				float r = (float)i / RINGS, a = 2 * PI * j / SEGS;
				b.v.push_back({ glm::vec3(r * std::cos(a), 0, r * std::sin(a)), glm::vec3(0, 1, 0), glm::vec2(r, 0) });
			}
		for (int j = 0; j < SEGS; ++j)
			b.idx.insert(b.idx.end(), { 0u, (unsigned)(1 + (j + 1) % SEGS), (unsigned)(1 + j) });
		for (int i = 1; i < RINGS; ++i)
			for (int j = 0; j < SEGS; ++j) {
				unsigned a0 = 1 + (i - 1) * SEGS + j, a1 = 1 + (i - 1) * SEGS + (j + 1) % SEGS;
				unsigned b0 = a0 + SEGS, b1 = a1 + SEGS;
				b.idx.insert(b.idx.end(), { a0, a1, b1, a0, b1, b0 });
			}
		pondDisc.upload(b);
		b.clear();
	}

	// ---- control point cube
	b.box(glm::mat4(1), glm::vec3(1.0f));
	cube.upload(b);
	b.clear();

	buildScenery();

	// ---- train car (local frame: x right, y up, z forward, origin on the rails)
	{
		MeshBuilder paint, dark, chrome;
		auto T = [](float x, float y, float z) { return glm::translate(glm::mat4(1), glm::vec3(x, y, z)); };
		paint.box(T(0, 0.86f, 0), glm::vec3(0.80f, 0.30f, 1.40f));                   // tub
		paint.box(T(0, 0.80f, 1.46f), glm::vec3(0.80f, 0.24f, 0.08f));               // front panel
		paint.box(T(0, 0.80f, -1.46f), glm::vec3(0.80f, 0.24f, 0.08f));              // back panel
		dark.box(T(0, 0.48f, 0), glm::vec3(0.55f, 0.08f, 1.30f));                    // chassis
		for (int row = 0; row < 2; ++row) {
			float z = row ? -0.62f : 0.62f;
			dark.box(T(0, 1.18f, z), glm::vec3(0.66f, 0.06f, 0.30f));                 // seat
			dark.box(T(0, 1.48f, z - 0.30f), glm::vec3(0.66f, 0.34f, 0.06f));         // seat back
			chrome.cylinder(glm::vec3(-0.62f, 1.36f, z + 0.18f), glm::vec3(0.62f, 1.36f, z + 0.18f), 0.035f);
		}
		chrome.cylinder(glm::vec3(0.81f, 1.17f, -1.45f), glm::vec3(0.81f, 1.17f, 1.45f), 0.04f);
		chrome.cylinder(glm::vec3(-0.81f, 1.17f, -1.45f), glm::vec3(-0.81f, 1.17f, 1.45f), 0.04f);
		carPaint.upload(paint);
		carDark.upload(dark);
		carChrome.upload(chrome);

		MeshBuilder bg, wh;
		bg.box(T(0, 0.30f, 0), glm::vec3(0.70f, 0.06f, 0.32f));
		for (int sx = -1; sx <= 1; sx += 2)
			for (int sz = -1; sz <= 1; sz += 2)
				wh.cylinder(glm::vec3(sx * 0.66f, 0.20f, sz * 0.22f), glm::vec3(sx * 0.54f, 0.20f, sz * 0.22f), 0.13f, 16);
		bogie.upload(bg);
		wheels.upload(wh);
	}
}

//========================================================================
// track geometry (rebuilt when the curve changes)
//========================================================================
void Renderer::buildTrack(CTrack& track, bool arcLength)
{
	float L = track.totalLength;
	if (L <= 0) return;
	int N = std::max(16, (int)std::ceil(L / 0.5f));

	std::vector<glm::vec3> cl, cr, cs, rt, up;
	for (int k = 0; k <= N; ++k) {
		Frame f = toFrame(track.frameAtS(L * k / N));
		cl.push_back(f.pos - f.right * (0.60f * TRAIN_SCALE));
		cr.push_back(f.pos + f.right * (0.60f * TRAIN_SCALE));
		cs.push_back(f.pos - f.up * (0.42f * TRAIN_SCALE));
		rt.push_back(f.right);
		up.push_back(f.up);
	}
	MeshBuilder r, s, t, su;
	r.tube(cl, rt, up, 0.06f * TRAIN_SCALE, 8);
	r.tube(cr, rt, up, 0.06f * TRAIN_SCALE, 8);
	s.tube(cs, rt, up, 0.17f * TRAIN_SCALE, 12);

	// ties: uniformly spaced in arc length, or (to show the difference)
	// uniformly spaced in the curve parameter
	int nt = std::max(8, (int)(L / (1.1f * TRAIN_SCALE)));
	float n = (float)track.points.size();
	for (int k = 0; k < nt; ++k) {
		float u = arcLength ? track.sToU(L * k / nt) : n * k / nt;
		glm::mat4 m = frameMatrix(toFrame(track.frameAtU(u)));
		glm::mat4 ms = m * glm::scale(glm::mat4(1), glm::vec3(TRAIN_SCALE));
		t.box(ms * glm::translate(glm::mat4(1), glm::vec3(0, -0.10f, 0)), glm::vec3(0.72f, 0.05f, 0.09f));
		s.box(ms * glm::translate(glm::mat4(1), glm::vec3(0, -0.27f, 0)), glm::vec3(0.07f, 0.14f, 0.07f));
	}

	// supports down to the ground / lagoon floor
	for (float d = 0; d < L; d += 7.0f) {
		Frame f = toFrame(track.frameAtS(d));
		if (f.up.y < 0.5f) continue;
		glm::vec3 top = f.pos - f.up * (0.55f * TRAIN_SCALE);
		float g = groundHeight(top.x, top.z);
		if (top.y - g < 0.8f) continue;
		su.cylinder(glm::vec3(top.x, g - 0.6f, top.z), top, 0.20f * TRAIN_SCALE, 12);
		su.box(glm::translate(glm::mat4(1), glm::vec3(top.x, g, top.z)), glm::vec3(0.45f, 0.25f, 0.45f));
	}
	rails.upload(r);
	spine.upload(s);
	ties.upload(t);
	supports.upload(su);
}

//========================================================================
// init / frame
//========================================================================
bool Renderer::init()
{
	char info[512];
	snprintf(info, sizeof(info), "GL_VERSION: %s\nGL_RENDERER: %s\nGL_VENDOR: %s",
	         (const char*)glGetString(GL_VERSION), (const char*)glGetString(GL_RENDERER),
	         (const char*)glGetString(GL_VENDOR));
	glInfo = info;
	{
		std::string r = (const char*)glGetString(GL_RENDERER);
		discreteGPU = r.find("NVIDIA") != std::string::npos || r.find("GeForce") != std::string::npos ||
		              r.find("RTX") != std::string::npos || r.find("Radeon RX") != std::string::npos ||
		              r.find("Radeon Pro") != std::string::npos || r.find("Arc(TM) A") != std::string::npos;
		softwareGL = r.find("llvmpipe") != std::string::npos || r.find("softpipe") != std::string::npos ||
		             r.find("GDI Generic") != std::string::npos;
	}
	printf("%s\n", info);

	ok = scene.load("scene.vert", "scene.frag")
	  && shadow.load("scene.vert", "shadow.frag")
	  && sky.load("fullscreen.vert", "sky.frag")
	  && water.load("water.vert", "water.frag")
	  && post.load("fullscreen.vert", "post.frag")
	  && bright.load("fullscreen.vert", "bright.frag")
	  && down.load("fullscreen.vert", "down.frag")
	  && up.load("fullscreen.vert", "up.frag")
	  && rays.load("fullscreen.vert", "rays.frag")
	  && legacyScene.load("legacy.vert", "scene.frag", true)
	  && legacyShadow.load("legacy.vert", "shadow.frag", true)
	  && sim.load("fullscreen.vert", "sim.frag")
	  && ssao.load("fullscreen.vert", "ssao.frag")
	  && aoApply.load("fullscreen.vert", "aoapply.frag");
	if (!ok) return false;

	glGenVertexArrays(1, &emptyVAO);
	buildStatic();

	// shadow map
	glGenFramebuffers(1, &shadowMap.fbo);
	glGenTextures(1, &shadowMap.depth);
	shadowMap.w = shadowMap.h = 2048;
	glBindTexture(GL_TEXTURE_2D, shadowMap.depth);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, shadowMap.w, shadowMap.h, 0, GL_DEPTH_COMPONENT, GL_FLOAT, nullptr);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
	float border[4] = { 1, 1, 1, 1 };
	glTexParameterfv(GL_TEXTURE_2D, GL_TEXTURE_BORDER_COLOR, border);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL);
	glBindFramebuffer(GL_FRAMEBUFFER, shadowMap.fbo);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, shadowMap.depth, 0);
	glDrawBuffer(GL_NONE);
	glReadBuffer(GL_NONE);
	glBindFramebuffer(GL_FRAMEBUFFER, 0);

	// the near cascade: same format, compare only
	glGenFramebuffers(1, &shadowNear.fbo);
	glGenTextures(1, &shadowNear.depth);
	shadowNear.w = shadowNear.h = 2048;
	glBindTexture(GL_TEXTURE_2D, shadowNear.depth);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, 2048, 2048, 0, GL_DEPTH_COMPONENT, GL_FLOAT, nullptr);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
	glTexParameterfv(GL_TEXTURE_2D, GL_TEXTURE_BORDER_COLOR, border);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL);
	glBindFramebuffer(GL_FRAMEBUFFER, shadowNear.fbo);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, shadowNear.depth, 0);
	glDrawBuffer(GL_NONE);
	glReadBuffer(GL_NONE);
	glBindFramebuffer(GL_FRAMEBUFFER, 0);

	// the shadow map is read two ways: depth compare (filtering) and raw
	// depth (PCSS blocker search); sampler objects override the texture state
	glGenSamplers(1, &samplerCmp);
	glSamplerParameteri(samplerCmp, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glSamplerParameteri(samplerCmp, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glSamplerParameteri(samplerCmp, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
	glSamplerParameteri(samplerCmp, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
	glSamplerParameterfv(samplerCmp, GL_TEXTURE_BORDER_COLOR, border);
	glSamplerParameteri(samplerCmp, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
	glSamplerParameteri(samplerCmp, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL);
	glGenSamplers(1, &samplerRaw);
	glSamplerParameteri(samplerRaw, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glSamplerParameteri(samplerRaw, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	glSamplerParameteri(samplerRaw, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
	glSamplerParameteri(samplerRaw, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
	glSamplerParameterfv(samplerRaw, GL_TEXTURE_BORDER_COLOR, border);
	glSamplerParameteri(samplerRaw, GL_TEXTURE_COMPARE_MODE, GL_NONE);

	// late afternoon sun, ~27 degrees above the horizon
	sunDir = glm::normalize(glm::vec3(0.70f, 0.42f, 0.45f));
	sunColor = glm::vec3(8.0f, 7.5f, 6.8f);
	bool haveSky = loadTextures();
	loadModels();
	loadHeightMaps();
	initSimulation();
	updateLight(glm::vec3(0));
	Program* all[] = { &scene, &shadow, &sky, &water, &post, &bright, &down, &up, &rays, &legacyScene, &legacyShadow };
	for (Program* p : all) {
		p->use();
		p->set("uSky", 4);
		p->set("uSkyScale", skyScale);
		p->set("uHasSky", haveSky ? 1 : 0);
		p->set("uAlb", 7);  p->set("uNor", 8);  p->set("uRgh", 9);
		p->set("uAlb2", 10); p->set("uNor2", 11); p->set("uRgh2", 12);
		p->set("uAlb3", 13); p->set("uNor3", 14); p->set("uRgh3", 15);
		p->set("uAlb4", 0);
	}
	glUseProgram(0);
	return true;
}

// the shadow map covers a square of SHADOW_SIZE meters around `center`,
// snapped to whole texels so the shadows do not shimmer when it moves
glm::mat4 Renderer::lightMatrix(glm::vec3 center, float size, int res)
{
	glm::mat4 lv = glm::lookAt(sunDir * 400.0f, glm::vec3(0), glm::vec3(0, 1, 0));
	glm::vec4 c = lv * glm::vec4(center, 1.0f);
	float texel = size / res;
	float cx = std::floor(c.x / texel) * texel, cy = std::floor(c.y / texel) * texel;
	float h = size * 0.5f;
	return glm::ortho(cx - h, cx + h, cy - h, cy + h, -c.z - 500.0f, -c.z + 500.0f) * lv;
}

void Renderer::updateLight(glm::vec3 center)
{
	glm::mat4 lv = glm::lookAt(sunDir * 400.0f, glm::vec3(0), glm::vec3(0, 1, 0));
	glm::vec4 c = lv * glm::vec4(center, 1.0f);
	float texel = SHADOW_SIZE / shadowMap.w;
	float cx = std::floor(c.x / texel) * texel, cy = std::floor(c.y / texel) * texel;
	float h = SHADOW_SIZE * 0.5f;
	glm::mat4 lp = glm::ortho(cx - h, cx + h, cy - h, cy + h, -c.z - 500.0f, -c.z + 500.0f);
	lightVP = lp * lv;
}

void Renderer::setFrameUniforms(Program& p, const FrameParams& fp, const glm::mat4& view, const glm::mat4& proj,
                                const glm::vec3& camPos)
{
	p.set("uViewProj", proj * view);
	p.set("uCamPos", camPos);
	p.set("uTime", fp.time);
	p.set("uSunDir", sunDir);
	p.set("uSunColor", dimSun ? sunColor * 0.08f : sunColor);
	p.set("uWaterLevel", WATER_LEVEL);
	p.set("uLightVP", lightVP);
	p.set("uFogDensity", fp.topView ? 0.0f : 0.00035f * fp.fogScale);
	p.set("uHeadOn", fp.headOn ? 1 : 0);
	p.set("uHeadPos", fp.headPos);
	p.set("uHeadDir", fp.headDir);
}

void Renderer::drawMesh(Program& p, const Mesh& m, const Material& mat, const glm::mat4& model, bool shadowPass)
{
	p.set("uModel", model);
	p.set("uKind", mat.kind);          // also in the shadow pass: leaves sway
	if (!shadowPass) {
		p.set("uColor", mat.color);
		p.set("uRough", mat.rough);
		p.set("uMetal", mat.metal);
		p.set("uEmissive", mat.emissive);
		p.set("uTint", mat.tint);
		p.set("uRoughMul", mat.roughMul);
		bool tex = mat.tex && mat.tex->ok();
		p.set("uTexMode", tex ? mat.texMode : (int)TEX_NONE);
		p.set("uTexScale", mat.texScale);
		if (tex) bindTexSet(7, *mat.tex);
		if (tex && mat.texMode == TEX_GROUND) {
			bindTexSet(10, texDamp);
			bindTexSet(13, texGrass);
			glActiveTexture(GL_TEXTURE0);
			glBindTexture(GL_TEXTURE_2D, texRock.albedo);
		}
	}
	m.draw();
}

void Renderer::drawScene(const CTrack& track, const FrameParams& fp, Program& p, bool shadowPass)
{
	const glm::mat4 I(1);
	Material groundM;  groundM.kind = MAT_GROUND; groundM.rough = 0.9f;
	groundM.tex = &texSand; groundM.texMode = TEX_GROUND; groundM.texScale = 0.33f;
	Material steel;    steel.color = glm::vec3(0.60f, 0.60f, 0.58f); steel.metal = 1; steel.rough = 0.30f;
	Material painted;  painted.color = glm::vec3(0.62f, 0.62f, 0.60f); painted.rough = 0.45f;
	// coaster steel is painted: plain white paint reads better than the dark plate texture
	painted.color = glm::vec3(0.75f, 0.75f, 0.72f); painted.rough = 0.35f;
	Material wood;     wood.kind = MAT_WOOD; wood.rough = 0.8f;
	wood.tex = &texPlanks; wood.texMode = TEX_UV; wood.texScale = 0.6f;
	Material bark;     bark.kind = MAT_BARK; bark.rough = 0.9f;
	bark.tex = &texBark; bark.texMode = TEX_UV; bark.texScale = 0.6f;
	Material leaf;     leaf.kind = MAT_LEAF; leaf.rough = 0.55f;
	Material rock;     rock.kind = MAT_ROCK; rock.rough = 0.85f;
	rock.tex = &texRock; rock.texMode = TEX_TRIPLANAR; rock.texScale = 0.45f;
	Material paint;    paint.color = glm::vec3(0.55f, 0.02f, 0.015f); paint.rough = 0.25f;
	Material darkM;    darkM.color = glm::vec3(0.03f, 0.03f, 0.035f); darkM.rough = 0.6f;
	Material chrome;   chrome.color = glm::vec3(0.9f, 0.9f, 0.9f); chrome.metal = 1; chrome.rough = 0.15f;
	Material wheelM;   wheelM.color = glm::vec3(0.25f, 0.25f, 0.25f); wheelM.metal = 1; wheelM.rough = 0.4f;

	if (!shadowPass) drawMesh(p, ground, groundM, I, false);
	drawMesh(p, rocks, rock, I, shadowPass);
	drawMesh(p, palmBark, bark, I, shadowPass);
	drawMesh(p, palmLeaf, leaf, I, shadowPass);
	if (!shadowPass && fp.quality > 0) {
		Material grassM; grassM.kind = MAT_GRASS; grassM.rough = 0.7f;
		drawMesh(p, grass, grassM, I, false);
	}
	if (fp.ownTrack) {
	drawMesh(p, supports, painted, I, shadowPass);
	drawMesh(p, spine, painted, I, shadowPass);
	drawMesh(p, ties, wood, I, shadowPass);
	drawMesh(p, rails, steel, I, shadowPass);

	for (int i = 0; i < NUM_CARS; ++i) {
		glm::mat4 cm = frameMatrix(carFrame(track, fp.trainS, i)) * glm::scale(glm::mat4(1), glm::vec3(TRAIN_SCALE));
		drawMesh(p, carPaint, paint, cm, shadowPass);
		drawMesh(p, carDark, darkM, cm, shadowPass);
		drawMesh(p, carChrome, chrome, cm, shadowPass);
		for (int e = 0; e < 2; ++e) {
			glm::mat4 bm = frameMatrix(bogieFrame(track, fp.trainS, i, e)) * glm::scale(glm::mat4(1), glm::vec3(TRAIN_SCALE));
			drawMesh(p, bogie, darkM, bm, shadowPass);
			drawMesh(p, wheels, wheelM, bm, shadowPass);
		}
	}
	}

	if (legacyOpaque && !fp.skipLegacy) {
		drawLegacy(fp, shadowPass);
		p.use();
	}

	if (fp.showPoints && !shadowPass) {
		for (size_t i = 0; i < track.points.size(); ++i) {
			const ControlPoint& cp = track.points[i];
			glm::vec3 up = glm::normalize(glm::vec3(cp.orient.x, cp.orient.y, cp.orient.z));
			glm::vec3 rt = glm::normalize(glm::cross(std::fabs(up.y) < 0.9f ? glm::vec3(0, 1, 0) : glm::vec3(1, 0, 0), up));
			Frame f;
			f.pos = glm::vec3(cp.pos.x, cp.pos.y, cp.pos.z);
			f.up = up; f.right = rt; f.fwd = glm::cross(rt, up);
			Material m;
			bool sel = (int)i == fp.selected;
			m.color = sel ? glm::vec3(0.9f, 0.75f, 0.05f) : glm::vec3(0.8f, 0.08f, 0.05f);
			m.emissive = m.color * 0.6f;
			m.rough = 0.4f;
			drawMesh(p, cube, m, frameMatrix(f) * glm::scale(glm::mat4(1), glm::vec3(0.6f)), false);
		}
	}
}

void Renderer::drawLegacy(const FrameParams& fp, bool shadowPass)
{
	Program& lp = shadowPass ? legacyShadow : legacyScene;
	lp.use();
	lp.set("uViewProj", passViewProj);
	lp.set("uClipPlane", passClip);
	lp.set("uTime", fp.time);
	if (!shadowPass) {
		lp.set("uCamPos", passCamPos);
		lp.set("uSunDir", sunDir);
		lp.set("uSunColor", dimSun ? sunColor * 0.08f : sunColor);
		lp.set("uWaterLevel", WATER_LEVEL);
		lp.set("uLightVP", lightVP);
		lp.set("uFogDensity", fp.topView ? 0.0f : 0.00035f * fp.fogScale);
		lp.set("uHeadOn", fp.headOn ? 1 : 0);
		lp.set("uHeadPos", fp.headPos);
		lp.set("uHeadDir", fp.headDir);
		lp.set("uShadow", 5);
		lp.set("uShadowRaw", 6);
		lp.set("uShadowTexel", 1.0f / shadowMap.w);
		lp.set("uShadowDepthRange", 1000.0f);
		lp.set("uShadowWorldSize", SHADOW_SIZE);
		lp.set("uCaustics", (fp.caustics && fp.quality > 0) ? 1 : 0);
		lp.set("uVertexColor", 1);
		lp.set("uKind", (int)MAT_PLAIN);
		lp.set("uRough", 0.55f);
		lp.set("uMetal", 0.0f);
		lp.set("uEmissive", glm::vec3(0));
		lp.set("uTexMode", (int)TEX_NONE);
	}
	glMatrixMode(GL_MODELVIEW);
	glPushMatrix();
	glLoadIdentity();
	curFp = &fp;
	curShadowPass = shadowPass;
	legacyOpaque(shadowPass);
	curFp = nullptr;
	glMatrixMode(GL_MODELVIEW);
	glPopMatrix();
	glDisable(GL_BLEND);
	glEnable(GL_DEPTH_TEST);
	glDepthMask(GL_TRUE);
	glDisable(GL_CULL_FACE);
}

void Renderer::drawSky(const glm::mat4& view, const glm::mat4& proj, const glm::vec3& camPos, float time)
{
	sky.use();
	sky.set("uInvViewProj", glm::inverse(proj * view));
	sky.set("uCamPos", camPos);
	sky.set("uTime", time);
	sky.set("uSunDir", sunDir);
	sky.set("uSunColor", dimSun ? sunColor * 0.08f : sunColor);
	glDisable(GL_DEPTH_TEST);
	glDepthMask(GL_FALSE);
	glBindVertexArray(emptyVAO);
	glDrawArrays(GL_TRIANGLES, 0, 3);
	glDepthMask(GL_TRUE);
	glEnable(GL_DEPTH_TEST);
}

void Renderer::render(CTrack& track, const FrameParams& fp, int width, int height)
{
	if (!ok || width < 4 || height < 4) return;
	// software OpenGL draws everything at half size (the window gets the
	// scaled-up result); with a GPU this is the full window
	const int fullW = width, fullH = height;
	if (softwareGL) {
		width = std::max(4, width / 2);
		height = std::max(4, height / 2);
	}

	size_t h = shapeHash(track);
	if (h != trackHash || fp.arcLength != trackArc) {
		buildTrack(track, fp.arcLength);
		trackHash = h;
		trackArc = fp.arcLength;
	}
	int wantDiv = fp.quality >= 2 ? 2 : 3;
	if (hdr.w != width || hdr.h != height || wantDiv != reflDiv) {
		reflDiv = wantDiv;
		hdr.create(width, height, true);
		refr.create(width, height, true);
		refl.create(std::max(4, width / reflDiv), std::max(4, height / reflDiv), false);
		raysFBO.create(std::max(4, width / 2), std::max(4, height / 2), false);
		aoFBO.create(std::max(4, width / 2), std::max(4, height / 2), false);
		int bw = width, bh = height;
		for (int i = 0; i < BLOOM_LEVELS; ++i) {
			bw = std::max(2, bw / 2); bh = std::max(2, bh / 2);
			bloom[i].create(bw, bh, false);
		}
	}

	const Camera& cam = fp.cam;
	stepSimulation(fp);
	glActiveTexture(GL_TEXTURE4);
	glBindTexture(GL_TEXTURE_2D, skyTex);
	glActiveTexture(GL_TEXTURE1);
	glBindTexture(GL_TEXTURE_2D_ARRAY, hmArray);
	glActiveTexture(GL_TEXTURE2);
	glBindTexture(GL_TEXTURE_2D, simTex[simCur]);
	glActiveTexture(GL_TEXTURE0);
	if (dimSun) {			// --dim: dusk, so the headlight shows
		Program* lit[] = { &scene, &legacyScene, &water, &sky };
		for (Program* p : lit) { p->use(); p->set("uSkyScale", skyScale * 0.06f); }
	}
	setWaterUniforms(scene, fp);
	setWaterUniforms(legacyScene, fp);
	setWaterUniforms(water, fp);
	glDisable(GL_LIGHTING);
	glDisable(GL_COLOR_MATERIAL);
	glDisable(GL_CULL_FACE);
	glDisable(GL_BLEND);
	glEnable(GL_DEPTH_TEST);
	glDepthFunc(GL_LESS);

	// 1. shadow map, centered where the camera looks at the ground
	{
		glm::mat4 inv = glm::inverse(cam.view);
		glm::vec3 fwd = -glm::vec3(inv[2]);
		glm::vec3 c = cam.pos;
		if (cam.ortho) c = glm::vec3(cam.pos.x, 0, cam.pos.z);
		else if (fwd.y < -0.05f) {
			float t = std::min((cam.pos.y - 0.0f) / -fwd.y, 400.0f);
			c = cam.pos + fwd * t;
		} else c = cam.pos + fwd * 60.0f;
		updateLight(c);
	}
	glBindFramebuffer(GL_FRAMEBUFFER, shadowMap.fbo);
	glViewport(0, 0, shadowMap.w, shadowMap.h);
	glClear(GL_DEPTH_BUFFER_BIT);
	if (fp.quality > 0) {			// Low: an empty shadow map = no shadows
	glEnable(GL_POLYGON_OFFSET_FILL);
	glPolygonOffset(2.0f, 4.0f);
	shadow.use();
	shadow.set("uViewProj", lightVP);
	shadow.set("uClipPlane", glm::vec4(0, 0, 0, 1));
	shadow.set("uTime", fp.time);
	passViewProj = lightVP;
	passClip = glm::vec4(0, 0, 0, 1);
	passCamPos = sunDir * 400.0f;
	{
		FrameParams sp = fp;
		sp.skipLegacy = fp.quality < 2;	// Medium: no shadows of the game objects
		drawScene(track, sp, shadow, true);
	}
	glDisable(GL_POLYGON_OFFSET_FILL);
	}
	bool cascade = fp.quality >= 2 && !cam.ortho;
	if (cascade) {
		glm::mat4 inv = glm::inverse(cam.view);
		glm::vec3 fwd = -glm::vec3(inv[2]);
		glm::vec3 c = cam.pos + glm::normalize(glm::vec3(fwd.x, std::min(fwd.y, 0.0f), fwd.z) + glm::vec3(0, -0.0001f, 0)) * 25.0f;
		lightVPNear = lightMatrix(c, SHADOW_NEAR_SIZE, shadowNear.w);
		glBindFramebuffer(GL_FRAMEBUFFER, shadowNear.fbo);
		glViewport(0, 0, shadowNear.w, shadowNear.h);
		glClear(GL_DEPTH_BUFFER_BIT);
		glEnable(GL_POLYGON_OFFSET_FILL);
		glPolygonOffset(2.0f, 4.0f);
		shadow.use();
		shadow.set("uViewProj", lightVPNear);
		passViewProj = lightVPNear;
		drawScene(track, fp, shadow, true);
		glDisable(GL_POLYGON_OFFSET_FILL);
		if (getenv("SHADOWDEBUG")) {
			std::vector<float> d(2048 * 2048);
			glBindTexture(GL_TEXTURE_2D, shadowNear.depth);
			glGetTexImage(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT, GL_FLOAT, d.data());
			float lo = 1; int n = 0;
			for (float v : d) { lo = std::min(lo, v); if (v < 1) ++n; }
			printf("near shadow: min depth %.4f, %d texels covered\n", lo, n);
		}
	}

	// common scene uniforms
	scene.use();
	scene.set("uShadow", 5);
	scene.set("uShadowTexel", 1.0f / shadowMap.w);
	scene.set("uShadowRaw", 6);
	scene.set("uShadowDepthRange", 1000.0f);
	scene.set("uShadowWorldSize", SHADOW_SIZE);
	scene.set("uCaustics", (fp.caustics && fp.quality > 0) ? 1 : 0);
	scene.set("uVertexColor", 0);
	scene.set("uShadowQuality", fp.quality >= 2 ? 1 : 0);
	Program* cascadeUsers[] = { &legacyScene, &scene };
	for (Program* cp : cascadeUsers) {
		cp->use();
		cp->set("uShadowQuality", fp.quality >= 2 ? 1 : 0);
		cp->set("uCascade", cascade ? (getenv("SHADOWDEBUG") ? 2 : 1) : 0);
		cp->set("uLightVPNear", lightVPNear);
		cp->set("uShadowNear", 3);
		cp->set("uShadowNearTexel", 1.0f / shadowNear.w);
	}
	glActiveTexture(GL_TEXTURE3);
	glBindTexture(GL_TEXTURE_2D, shadowNear.depth);
	glActiveTexture(GL_TEXTURE0);
	glActiveTexture(GL_TEXTURE5);
	glBindTexture(GL_TEXTURE_2D, shadowMap.depth);
	glBindSampler(5, samplerCmp);
	glActiveTexture(GL_TEXTURE6);
	glBindTexture(GL_TEXTURE_2D, shadowMap.depth);
	glBindSampler(6, samplerRaw);
	glActiveTexture(GL_TEXTURE0);

	// 2. planar reflection: mirror the camera about the water plane
	bool planar = fp.planarReflection && !cam.ortho && fp.quality > 0;
	if (planar) {
		glm::mat4 M(1);
		M[1][1] = -1;
		M[3][1] = 2 * WATER_LEVEL;
		glm::mat4 rview = cam.view * M;
		glm::vec3 rpos(cam.pos.x, 2 * WATER_LEVEL - cam.pos.y, cam.pos.z);
		glBindFramebuffer(GL_FRAMEBUFFER, refl.fbo);
		glViewport(0, 0, refl.w, refl.h);
		glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
		drawSky(rview, cam.proj, rpos, fp.time);
		glEnable(GL_CLIP_DISTANCE0);
		scene.use();
		setFrameUniforms(scene, fp, rview, cam.proj, rpos);
		scene.set("uClipPlane", glm::vec4(0, 1, 0, -(WATER_LEVEL - 0.05f)));
		scene.set("uCaustics", 0);
		FrameParams noPoints = fp;
		noPoints.showPoints = false;
		// the old immediate-mode game objects are costly: only High draws
		// them a third time for the water's reflection
		noPoints.skipLegacy = fp.quality < 2;
		passViewProj = cam.proj * rview;
		passClip = glm::vec4(0, 1, 0, -(WATER_LEVEL - 0.05f));
		passCamPos = rpos;
		drawScene(track, noPoints, scene, false);
		scene.set("uCaustics", (fp.caustics && fp.quality > 0) ? 1 : 0);
		glDisable(GL_CLIP_DISTANCE0);
	}

	// 3. main HDR pass
	glBindFramebuffer(GL_FRAMEBUFFER, hdr.fbo);
	glViewport(0, 0, width, height);
	glClearColor(0.5f, 0.6f, 0.7f, 1);
	glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
	if (!cam.ortho) drawSky(cam.view, cam.proj, cam.pos, fp.time);
	scene.use();
	setFrameUniforms(scene, fp, cam.view, cam.proj, cam.pos);
	scene.set("uClipPlane", glm::vec4(0, 0, 0, 1));
	passViewProj = cam.proj * cam.view;
	passClip = glm::vec4(0, 0, 0, 1);
	passCamPos = cam.pos;
	ponds.clear();
	collectPonds = true;
	drawScene(track, fp, scene, false);
	collectPonds = false;

	// 4. copy color + depth for refraction
	glBindFramebuffer(GL_READ_FRAMEBUFFER, hdr.fbo);
	glBindFramebuffer(GL_DRAW_FRAMEBUFFER, refr.fbo);
	glBlitFramebuffer(0, 0, width, height, 0, 0, width, height, GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT, GL_NEAREST);
	glBindFramebuffer(GL_FRAMEBUFFER, hdr.fbo);

	// 4b. SSAO (High): contact shadows in corners and under things, from the
	// depth of the opaque scene; multiplied into the image before the water
	if (fp.quality >= 2 && !cam.ortho) {
		glDisable(GL_DEPTH_TEST);
		glDepthMask(GL_FALSE);
		glBindVertexArray(emptyVAO);
		glBindFramebuffer(GL_FRAMEBUFFER, aoFBO.fbo);
		glViewport(0, 0, aoFBO.w, aoFBO.h);
		ssao.use();
		ssao.set("uDepth", 0);
		ssao.set("uProj", cam.proj);
		ssao.set("uInvProj", glm::inverse(cam.proj));
		ssao.set("uRadius", 3.0f);
		glActiveTexture(GL_TEXTURE0);
		glBindTexture(GL_TEXTURE_2D, refr.depth);
		glDrawArrays(GL_TRIANGLES, 0, 3);
		glBindFramebuffer(GL_FRAMEBUFFER, hdr.fbo);
		glViewport(0, 0, width, height);
		glEnable(GL_BLEND);
		glBlendFunc(GL_ZERO, GL_SRC_COLOR);
		aoApply.use();
		aoApply.set("uAO", 0);
		aoApply.set("uStrength", 0.75f);
		glBindTexture(GL_TEXTURE_2D, aoFBO.color);
		glDrawArrays(GL_TRIANGLES, 0, 3);
		glDisable(GL_BLEND);
		glDepthMask(GL_TRUE);
		glEnable(GL_DEPTH_TEST);
	}

	// 5. water
	water.use();
	setFrameUniforms(water, fp, cam.view, cam.proj, cam.pos);
	water.set("uInvViewProj", glm::inverse(cam.proj * cam.view));
	water.set("uScreen", glm::vec2((float)width, (float)height));
	water.set("uPlanar", planar ? 1 : 0);
	water.set("uReflTex", 10);
	water.set("uRefrColor", 11);
	water.set("uRefrDepth", 12);
	glActiveTexture(GL_TEXTURE10); glBindTexture(GL_TEXTURE_2D, refl.color);
	glActiveTexture(GL_TEXTURE11); glBindTexture(GL_TEXTURE_2D, refr.color);
	glActiveTexture(GL_TEXTURE12); glBindTexture(GL_TEXTURE_2D, refr.depth);
	glActiveTexture(GL_TEXTURE7);  glBindTexture(GL_TEXTURE_2D, texDamp.albedo);   // sky-mapping floor
	glActiveTexture(GL_TEXTURE0);
	water.set("uPond", 0);
	water.set("uPlace", glm::vec4(0, 0, 1, WATER_LEVEL));
	waterGrid.draw();

	// the small ponds: gentle ripples, sky reflection, the ground seen through
	// a fixed depth of water, a soft edge
	if (!ponds.empty()) {
		water.set("uPond", 1);
		water.set("uWaveMode", 0);
		water.set("uWaveScale", 0.35f * fp.waveScale);
		glEnable(GL_BLEND);
		glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
		for (const Pond& pd : ponds) {
			float level = pondLevel(pd.x, pd.z);
			if (level < -1e8f) continue;		// its hollow is dug after this frame
			water.set("uPlace", glm::vec4(pd.x, pd.z, 1.0f, level));
			water.set("uPondShape", glm::vec4(pd.rx * 1.1f, pd.rz * 1.1f, std::cos(pd.angle), std::sin(pd.angle)));
			pondDisc.draw();
		}
		glDisable(GL_BLEND);
		water.set("uPond", 0);
		water.set("uWaveMode", fp.waveMode);
		water.set("uWaveScale", fp.waveScale);
	}

	// translucent fixed-function things (smoke, effects) with the camera's matrices
	if (legacyTransparent) {
		glUseProgram(0);
		glBindVertexArray(0);
		glMatrixMode(GL_PROJECTION);
		glPushMatrix();
		glLoadMatrixf(&cam.proj[0][0]);
		glMatrixMode(GL_MODELVIEW);
		glPushMatrix();
		glLoadMatrixf(&cam.view[0][0]);
		legacyTransparent();
		glMatrixMode(GL_PROJECTION);
		glPopMatrix();
		glMatrixMode(GL_MODELVIEW);
		glPopMatrix();
		glDisable(GL_LIGHTING);
		glDisable(GL_BLEND);
		glDisable(GL_FOG);
		glEnable(GL_DEPTH_TEST);
		glDepthMask(GL_TRUE);
	}

	glBindVertexArray(emptyVAO);
	glDisable(GL_DEPTH_TEST);

	// the hollows for the ponds of this frame (rebuilds the ground when they moved)
	updatePondSites();

	// 6. bloom: bright pass, then down / up sample chain (not on Low)
	if (fp.quality > 0) {
	glBindFramebuffer(GL_FRAMEBUFFER, bloom[0].fbo);
	glViewport(0, 0, bloom[0].w, bloom[0].h);
	bright.use();
	bright.set("uSrc", 0);
	glActiveTexture(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_2D, hdr.color);
	glDrawArrays(GL_TRIANGLES, 0, 3);
	down.use();
	down.set("uSrc", 0);
	for (int i = 1; i < BLOOM_LEVELS; ++i) {
		glBindFramebuffer(GL_FRAMEBUFFER, bloom[i].fbo);
		glViewport(0, 0, bloom[i].w, bloom[i].h);
		down.set("uTexel", glm::vec2(1.0f / bloom[i - 1].w, 1.0f / bloom[i - 1].h));
		glBindTexture(GL_TEXTURE_2D, bloom[i - 1].color);
		glDrawArrays(GL_TRIANGLES, 0, 3);
	}
	up.use();
	up.set("uSrc", 0);
	glEnable(GL_BLEND);
	glBlendFunc(GL_ONE, GL_ONE);
	for (int i = BLOOM_LEVELS - 1; i > 0; --i) {
		glBindFramebuffer(GL_FRAMEBUFFER, bloom[i - 1].fbo);
		glViewport(0, 0, bloom[i - 1].w, bloom[i - 1].h);
		up.set("uTexel", glm::vec2(1.0f / bloom[i].w, 1.0f / bloom[i].h));
		glBindTexture(GL_TEXTURE_2D, bloom[i].color);
		glDrawArrays(GL_TRIANGLES, 0, 3);
	}
	glDisable(GL_BLEND);

	}

	// 7. god rays toward the sun on screen (High only)
	glm::vec4 sc = cam.proj * cam.view * glm::vec4(cam.pos + sunDir * 1000.0f, 1.0f);
	float sunVis = 0;
	glm::vec2 sunUV(0.5f);
	if (!cam.ortho && sc.w > 0 && fp.quality >= 2) {
		sunUV = glm::vec2(sc.x / sc.w, sc.y / sc.w) * 0.5f + 0.5f;
		glm::vec3 camFwd = -glm::vec3(glm::inverse(cam.view)[2]);
		sunVis = glm::smoothstep(0.1f, 0.6f, glm::dot(camFwd, sunDir));
	}
	glBindFramebuffer(GL_FRAMEBUFFER, raysFBO.fbo);
	glViewport(0, 0, raysFBO.w, raysFBO.h);
	glClearColor(0, 0, 0, 1);
	glClear(GL_COLOR_BUFFER_BIT);
	rays.use();
	rays.set("uDepth", 0);
	rays.set("uSunUV", sunUV);
	rays.set("uSunVis", sunVis);
	rays.set("uAspect", (float)width / height);
	rays.set("uTime", fp.time);
	glBindTexture(GL_TEXTURE_2D, refr.depth);   // depth of the opaque scene
	glDrawArrays(GL_TRIANGLES, 0, 3);

	// 8. post to the window: combine, tone map, grade
	glBindFramebuffer(GL_FRAMEBUFFER, 0);
	glViewport(0, 0, fullW, fullH);
	post.use();
	post.set("uHDR", 0);
	post.set("uBloom", 1);
	post.set("uRays", 2);
	post.set("uExposure", 0.9f);
	post.set("uBloomStrength", fp.quality > 0 ? 0.04f : 0.0f);
	post.set("uFXAA", fp.quality > 0 ? 1 : 0);
	post.set("uRayStrength", 0.08f);
	post.set("uSunColor", sunColor);
	glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, hdr.color);
	glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, bloom[0].color);
	glActiveTexture(GL_TEXTURE2); glBindTexture(GL_TEXTURE_2D, raysFBO.color);
	glDrawArrays(GL_TRIANGLES, 0, 3);

	// leave a clean state for the legacy picking code
	glBindVertexArray(0);
	glUseProgram(0);
	glEnable(GL_DEPTH_TEST);
	glBindSampler(5, 0);
	glBindSampler(6, 0);
	glActiveTexture(GL_TEXTURE1);
	glBindTexture(GL_TEXTURE_2D_ARRAY, 0);
	for (int u = 15; u >= 0; --u) {
		glActiveTexture(GL_TEXTURE0 + u);
		glBindTexture(GL_TEXTURE_2D, 0);
	}
}

// the ponds of this frame differ from the hollows in the ground: dig new ones
// (and rebuild the ground and what stands on it)
void Renderer::updatePondSites()
{
	auto same = [&]() {
		if (ponds.size() != sPonds.size()) return false;
		for (size_t i = 0; i < ponds.size(); ++i)
			if (std::fabs(ponds[i].x - sPonds[i].x) > 0.5f || std::fabs(ponds[i].z - sPonds[i].z) > 0.5f) return false;
		return true;
	};
	if (same()) return;
	std::vector<PondSite> sites;
	sPonds.clear();						// heights without any hollow
	for (const Pond& p : ponds)
		sites.push_back({ p.x, p.z, p.rx, p.rz, std::cos(p.angle), std::sin(p.angle), groundHeight(p.x, p.z) });
	sPonds = sites;
	buildGround();
	buildScenery();
	trackHash = 0;
}

float Renderer::pondLevel(float x, float z) const
{
	for (const PondSite& p : sPonds)
		if (std::fabs(p.x - x) < 0.5f && std::fabs(p.z - z) < 0.5f)
			return p.base - 0.3f;
	return -1e9f;
}
