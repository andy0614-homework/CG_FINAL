/************************************************************************
     File:        Renderer.H

     Comment:     Shader-based renderer of the whole scene.

                  Frame pipeline (all lighting in linear HDR):
                    1. shadow map (sun, orthographic)
                    2. planar reflection of the scene (mirrored camera,
                       clip plane at the water level, half resolution)
                    3. main HDR pass: sky, ground, lagoon floor, track,
                       train, scenery
                    4. copy of color + depth for refraction
                    5. water surface (reads 2 and 4)
                    6. post: ACES tone mapping + gamma to the window

                  Units are meters, Y is up. The lagoon is centered at
                  the origin.
*************************************************************************/
#pragma once

#include <glad/glad.h>
#include <glm/glm.hpp>
#include <functional>
#include <map>
#include <string>
#include <vector>

class CTrack;
struct TrackFrame;

// a track frame in glm form (the track itself uses Pnt3f)
struct Frame {
	glm::vec3 pos;
	glm::vec3 fwd;
	glm::vec3 up;
	glm::vec3 right;
};
Frame toFrame(const TrackFrame& f);

struct Vertex {
	glm::vec3 p;
	glm::vec3 n;
	glm::vec2 uv;
};

// CPU-side geometry, then uploaded into a Mesh
struct MeshBuilder {
	std::vector<Vertex> v;
	std::vector<unsigned> idx;

	void clear() { v.clear(); idx.clear(); }
	// box of half sizes `half`, placed by matrix m
	void box(const glm::mat4& m, glm::vec3 half);
	// closed cylinder from a to b
	void cylinder(glm::vec3 a, glm::vec3 b, float r, int sides = 12);
	// tube swept along a polyline with its own (right, up) frames
	void tube(const std::vector<glm::vec3>& c, const std::vector<glm::vec3>& right,
	          const std::vector<glm::vec3>& up, float r, int sides);
	void triangle(glm::vec3 a, glm::vec3 b, glm::vec3 c, glm::vec2 ta, glm::vec2 tb, glm::vec2 tc);
};

struct Mesh {
	GLuint vao = 0, vbo = 0, ebo = 0;
	GLsizei count = 0;
	void upload(const MeshBuilder& b);
	void draw() const;
};

struct Program {
	GLuint id = 0;
	std::map<std::string, GLint> locs;
	// compat = GLSL "compatibility" profile (reads gl_Vertex, gl_Color, ...)
	bool load(const char* vert, const char* frag, bool compat = false);
	void use() const { glUseProgram(id); }
	GLint loc(const char* name);
	void set(const char* n, int v) { glUniform1i(loc(n), v); }
	void set(const char* n, float v) { glUniform1f(loc(n), v); }
	void set(const char* n, const glm::vec2& v) { glUniform2fv(loc(n), 1, &v[0]); }
	void set(const char* n, const glm::vec3& v) { glUniform3fv(loc(n), 1, &v[0]); }
	void set(const char* n, const glm::vec4& v) { glUniform4fv(loc(n), 1, &v[0]); }
	void set(const char* n, const glm::mat4& m) { glUniformMatrix4fv(loc(n), 1, GL_FALSE, &m[0][0]); }
};

// material kinds understood by scene.frag
enum MaterialKind { MAT_PLAIN = 0, MAT_GROUND = 1, MAT_WOOD = 2, MAT_BARK = 3, MAT_LEAF = 4, MAT_ROCK = 5, MAT_GRASS = 6 };

// a PBR texture set from disk: albedo (sRGB), normal (OpenGL convention), roughness
struct TexSet {
	GLuint albedo = 0, normal = 0, rough = 0;
	bool ok() const { return albedo && normal && rough; }
};

// how scene.frag finds the texture coordinates (uTexMode)
enum TexMode { TEX_NONE = 0, TEX_UV = 1, TEX_TRIPLANAR = 2, TEX_GROUND = 3 };

// models made by tools/modelprep from downloaded glTF files (assets/models/<name>/<name>.mesh)
enum ModelId { MODEL_PENGUIN = 0, MODEL_CRAB, MODEL_COCONUT, MODEL_HUT, MODEL_COASTER, MODEL_COUNT };

struct Material {
	glm::vec3 tint = glm::vec3(1.0f);   // multiplies the albedo texture (glTF baseColorFactor)
	float roughMul = 1.0f;              // multiplies the roughness texture (glTF roughnessFactor)
	const TexSet* tex = nullptr;
	int texMode = TEX_NONE;
	float texScale = 1.0f;      // texture repeats per meter (uv / world units)
	glm::vec3 color = glm::vec3(0.5f);
	float rough = 0.5f;
	float metal = 0.0f;
	int kind = MAT_PLAIN;
	glm::vec3 emissive = glm::vec3(0);
};

struct Camera {
	glm::mat4 view = glm::mat4(1);
	glm::mat4 proj = glm::mat4(1);
	glm::vec3 pos = glm::vec3(0);
	bool ortho = false;
};

struct FrameParams {
	Camera cam;
	float time = 0;
	bool showPoints = true;
	int selected = -1;
	bool topView = false;
	bool arcLength = true;
	float waveScale = 1.0f;    // wave amplitude factor (all three modes)
	int waveMode = 0;          // 0 = sine (Gerstner) waves, 1 = height maps, 2 = wave equation
	// pushes into the wave equation this frame: x, z (m), radius (m), height (m)
	std::vector<glm::vec4> drops;
	bool planarReflection = true;
	bool caustics = true;
	bool ownTrack = true;      // false: the track and train come from the legacy callback
	float fogScale = 1.0f;
	// 0 Low: no shadows, no scene reflection, no bloom / god rays / caustics
	// 1 Medium: simple soft shadows, smaller reflection, no god rays
	// 2 High: everything
	int quality = 2;
	bool skipLegacy = false;   // leave out the legacy callback (in one pass)     // thicker haze (the downpour event in the game)
	float trainS = 0;          // where the train is (arc length)
	// the engine's headlight (a spot light)
	bool headOn = false;
	glm::vec3 headPos = glm::vec3(0), headDir = glm::vec3(0, 0, 1);
};

struct FBO {
	GLuint fbo = 0, color = 0, depth = 0;
	int w = 0, h = 0;
	void create(int w, int h, bool depthTexture);
	void destroy();
};

class Renderer {
public:
	static constexpr float WATER_LEVEL = -0.6f;
	static constexpr float LAGOON_SCALE = 2.4f;   // lagoon radius ~ 34 m * this, centered at the origin
	static constexpr float SHADOW_SIZE = 260.0f;  // meters covered by the shadow map
	static constexpr int NUM_CARS = 3;
	// the track and train are built at real size (meters) and scaled to the
	// game world (whose riders and penguins were made for bigger cars)
	static constexpr float TRAIN_SCALE = 2.2f;
	static constexpr float CAR_SPACING = 3.6f * TRAIN_SCALE; // between car centers

	// ground height of the island / lagoon floor at (x, z)
	static float groundHeight(float x, float z);
	// signed horizontal distance to the lagoon shore line (negative = inside)
	static float shoreDistance(float x, float z);

	// frame of car i (0 = front) when the train is at arc length s
	static Frame carFrame(const CTrack& t, float s, int i);
	static Frame bogieFrame(const CTrack& t, float s, int i, int end);
	static size_t shapeHash(const CTrack& t);
	static glm::mat4 frameMatrix(const Frame& f);

	// old fixed-function drawing code (the game objects, the game's track):
	// called with the GL modelview set to identity, so its matrices are model
	// matrices; it is shaded by legacy.vert + scene.frag (vertex colors)
	std::function<void(bool shadowPass)> legacyOpaque;
	// translucent fixed-function things (smoke, effects), drawn into the HDR
	// image after the water with the camera's own matrices
	std::function<void()> legacyTransparent;

	bool init();
	// Terrain button: hills that keep clear of the track (rebuilt when it changes)
	void updateTerrain(bool on, const CTrack& track, float time);
	void render(CTrack& track, const FrameParams& fp, int width, int height);

	std::string glInfo;
	bool dimSun = false;
	bool discreteGPU = false;
	bool softwareGL = false;   // Mesa llvmpipe / no driver  // from GL_RENDERER: a gaming GPU (High by default)       // --dim: a much weaker sun (to see the headlight)

	bool hasModel(ModelId id) const { return !models[id].empty(); }
	// draw a model with this model matrix, inside the legacy callback
	void drawModel(ModelId id, const glm::mat4& model);
	// small water (the game's pools and fishing spots), from the legacy
	// callback; drawn with the water shader after the scene
	void addPond(float x, float z, float rx, float rz, float angle, float level);
	void updatePondSites();
	float pondLevel(float x, float z) const;

private:
	void buildStatic();
	void buildGround();
	void buildScenery();
	size_t terrainKey = 0, pendingTerrainKey = 0;
	float pendingTerrainTime = 0;
	void buildTrack(CTrack& track, bool arcLength);
	void drawScene(const CTrack& track, const FrameParams& fp, Program& p, bool shadowPass);
	void drawMesh(Program& p, const Mesh& m, const Material& mat, const glm::mat4& model, bool shadowPass);
	void setFrameUniforms(Program& p, const FrameParams& fp, const glm::mat4& view, const glm::mat4& proj,
	                      const glm::vec3& camPos);
	void drawSky(const glm::mat4& view, const glm::mat4& proj, const glm::vec3& camPos, float time);

	bool ok = false;

	// textures (CC0, Poly Haven / ambientCG; see README)
	TexSet texSand, texDamp, texGrass, texRock, texBark, texPlanks, texMetal;
	GLuint skyTex = 0;          // equirectangular HDRI
	float skyScale = 1.0f;      // brings the HDRI to the brightness of our sun
	bool loadTextures();

	struct ModelPart {
		Mesh mesh;
		TexSet tex;
		Material mat;
	};
	std::vector<ModelPart> models[MODEL_COUNT];
	GLuint defaultWhite = 0, defaultNormal = 0;   // stand-ins for missing model textures
	void loadModels();

	// P4 water surface
	GLuint hmArray = 0;         // height map frames (texture array)
	int hmCount = 0;
	GLuint simTex[2] = { 0, 0 }, simFbo[2] = { 0, 0 }, simMask = 0;
	int simCur = 0;
	static const int SIM_N = 256;
	float simLastTime = -1;
	float simDropClock = 0;
	Program sim;
	void loadHeightMaps();
	void initSimulation();
	void stepSimulation(const FrameParams& fp);
	void setWaterUniforms(Program& p, const FrameParams& fp);

	// the pass being drawn, so the legacy callback can draw models in it
	const FrameParams* curFp = nullptr;
	bool curShadowPass = false;
	bool collectPonds = false;
	struct Pond { float x, z, rx, rz, angle, level; };
	std::vector<Pond> ponds;
	Mesh pondDisc;
	void bindTexSet(int unit, const TexSet& s);
	Program scene, shadow, sky, water, post;
	Program bright, down, up, rays;           // bloom + god rays
	Program legacyScene, legacyShadow;        // fixed-function geometry through the new lighting
	glm::mat4 passViewProj = glm::mat4(1);
	glm::vec3 passCamPos = glm::vec3(0);
	glm::vec4 passClip = glm::vec4(0, 0, 0, 1);
	void drawLegacy(const FrameParams& fp, bool shadowPass);
	void updateLight(glm::vec3 center);
	glm::mat4 lightMatrix(glm::vec3 center, float size, int res);
	GLuint samplerCmp = 0, samplerRaw = 0;    // shadow map: compare / raw depth
	GLuint emptyVAO = 0;

	Mesh ground, waterGrid, cube;
	Mesh rails, spine, ties, supports;
	Mesh palmBark, palmLeaf, rocks, grass;
	Mesh carPaint, carDark, carChrome, bogie, wheels;

	size_t trackHash = 0;
	bool trackArc = true;

	FBO shadowMap, hdr, refr, refl, raysFBO, aoFBO;
	FBO shadowNear;            // the near cascade (High): 70 m around what the camera looks at
	glm::mat4 lightVPNear = glm::mat4(1);
	static constexpr float SHADOW_NEAR_SIZE = 70.0f;
	Program ssao, aoApply;
	int reflDiv = 2;           // reflection resolution = window / reflDiv
	static const int BLOOM_LEVELS = 6;
	FBO bloom[BLOOM_LEVELS];
	glm::mat4 lightVP;
	glm::vec3 sunDir, sunColor;
};
