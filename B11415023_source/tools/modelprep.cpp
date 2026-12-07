/************************************************************************
     File:        modelprep.cpp

     Comment:     Offline tool: turns a downloaded glTF model (Sketchfab
                  export) into the small .mesh format the program loads.

                    modelprep <scene.gltf|.glb> <out_dir> <name>
                              [--tris N]        target triangle count (all parts)
                              [--height H]      final height in meters
                              [--length L]      or final length (z) in meters
                              [--rot X Y Z]     rotation in degrees (applied first)
                              [--crop-below F]  drop triangles in the lowest F of the
                                                height (e.g. a scanned ground patch)
                              [--keep-largest]  keep only the largest connected piece

                  Every material of the model becomes one part. For each part
                  the tool writes its base color / normal / roughness texture
                  (at most 1024 px) next to the .mesh file.

                  Libraries: tinygltf (MIT), meshoptimizer (MIT), OpenCV.
*************************************************************************/
#define TINYGLTF_IMPLEMENTATION
#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_WRITE_IMPLEMENTATION
#define TINYGLTF_NO_INCLUDE_RAPIDJSON
#include "tinygltf/tiny_gltf.h"
#include "meshoptimizer/meshoptimizer.h"

#pragma warning(push, 0)
#include <opencv2/core.hpp>
#include <opencv2/imgproc.hpp>
#include <opencv2/imgcodecs.hpp>
#pragma warning(pop)

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtc/type_ptr.hpp>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <functional>
#include <map>
#include <numeric>
#include <string>
#include <vector>

struct V { glm::vec3 p, n; glm::vec2 uv; };

struct Part {
	int material = -1;
	std::vector<V> v;
	std::vector<unsigned> idx;
};

// ---------------------------------------------------------------- glTF reading
template <class T>
static std::vector<T> readAccessor(const tinygltf::Model& m, int index, int comps)
{
	std::vector<T> out;
	if (index < 0) return out;
	const tinygltf::Accessor& a = m.accessors[index];
	const tinygltf::BufferView& bv = m.bufferViews[a.bufferView];
	const unsigned char* base = m.buffers[bv.buffer].data.data() + bv.byteOffset + a.byteOffset;
	int csize = tinygltf::GetComponentSizeInBytes(a.componentType);
	size_t stride = bv.byteStride ? bv.byteStride : (size_t)csize * comps;
	out.resize(a.count);
	for (size_t i = 0; i < a.count; ++i) {
		const unsigned char* e = base + i * stride;
		float f[4] = { 0, 0, 0, 0 };
		for (int c = 0; c < comps; ++c) {
			switch (a.componentType) {
			case TINYGLTF_COMPONENT_TYPE_FLOAT:          f[c] = ((const float*)e)[c]; break;
			case TINYGLTF_COMPONENT_TYPE_UNSIGNED_BYTE:  f[c] = ((const unsigned char*)e)[c] / (a.normalized ? 255.0f : 1.0f); break;
			case TINYGLTF_COMPONENT_TYPE_UNSIGNED_SHORT: f[c] = ((const unsigned short*)e)[c] / (a.normalized ? 65535.0f : 1.0f); break;
			case TINYGLTF_COMPONENT_TYPE_SHORT:          f[c] = ((const short*)e)[c] / (a.normalized ? 32767.0f : 1.0f); break;
			case TINYGLTF_COMPONENT_TYPE_BYTE:           f[c] = ((const signed char*)e)[c] / (a.normalized ? 127.0f : 1.0f); break;
			case TINYGLTF_COMPONENT_TYPE_UNSIGNED_INT:   f[c] = (float)((const unsigned*)e)[c]; break;
			}
		}
		memcpy(&out[i], f, sizeof(T));
	}
	return out;
}

static std::vector<unsigned> readIndices(const tinygltf::Model& m, int index, size_t vcount)
{
	std::vector<unsigned> out;
	if (index < 0) {
		out.resize(vcount);
		std::iota(out.begin(), out.end(), 0u);
		return out;
	}
	const tinygltf::Accessor& a = m.accessors[index];
	const tinygltf::BufferView& bv = m.bufferViews[a.bufferView];
	const unsigned char* base = m.buffers[bv.buffer].data.data() + bv.byteOffset + a.byteOffset;
	out.resize(a.count);
	for (size_t i = 0; i < a.count; ++i) {
		switch (a.componentType) {
		case TINYGLTF_COMPONENT_TYPE_UNSIGNED_BYTE:  out[i] = base[i]; break;
		case TINYGLTF_COMPONENT_TYPE_UNSIGNED_SHORT: out[i] = ((const unsigned short*)base)[i]; break;
		default:                                     out[i] = ((const unsigned*)base)[i]; break;
		}
	}
	return out;
}

static glm::mat4 nodeMatrix(const tinygltf::Node& n)
{
	if (n.matrix.size() == 16) {
		glm::mat4 m;
		for (int i = 0; i < 16; ++i) glm::value_ptr(m)[i] = (float)n.matrix[i];
		return m;
	}
	glm::mat4 m(1);
	if (n.translation.size() == 3) m = glm::translate(m, glm::vec3((float)n.translation[0], (float)n.translation[1], (float)n.translation[2]));
	if (n.rotation.size() == 4) m *= glm::mat4_cast(glm::quat((float)n.rotation[3], (float)n.rotation[0], (float)n.rotation[1], (float)n.rotation[2]));
	if (n.scale.size() == 3) m = glm::scale(m, glm::vec3((float)n.scale[0], (float)n.scale[1], (float)n.scale[2]));
	return m;
}

static void collect(const tinygltf::Model& m, int node, const glm::mat4& parent, std::map<int, Part>& parts)
{
	const tinygltf::Node& n = m.nodes[node];
	glm::mat4 world = parent * nodeMatrix(n);
	if (n.mesh >= 0) {
		glm::mat3 nm = glm::transpose(glm::inverse(glm::mat3(world)));
		for (const tinygltf::Primitive& pr : m.meshes[n.mesh].primitives) {
			if (pr.mode != TINYGLTF_MODE_TRIANGLES && pr.mode != -1) continue;
			auto pit = pr.attributes.find("POSITION");
			if (pit == pr.attributes.end()) continue;
			std::vector<glm::vec3> P = readAccessor<glm::vec3>(m, pit->second, 3);
			auto nit = pr.attributes.find("NORMAL");
			std::vector<glm::vec3> N = nit != pr.attributes.end() ? readAccessor<glm::vec3>(m, nit->second, 3) : std::vector<glm::vec3>();
			auto tit = pr.attributes.find("TEXCOORD_0");
			std::vector<glm::vec2> T = tit != pr.attributes.end() ? readAccessor<glm::vec2>(m, tit->second, 2) : std::vector<glm::vec2>();
			std::vector<unsigned> I = readIndices(m, pr.indices, P.size());

			Part& part = parts[pr.material];
			part.material = pr.material;
			unsigned base = (unsigned)part.v.size();
			for (size_t i = 0; i < P.size(); ++i) {
				V v;
				v.p = glm::vec3(world * glm::vec4(P[i], 1));
				v.n = N.empty() ? glm::vec3(0) : glm::normalize(nm * N[i]);
				v.uv = T.empty() ? glm::vec2(0) : T[i];
				part.v.push_back(v);
			}
			bool flip = glm::determinant(glm::mat3(world)) < 0;
			for (size_t i = 0; i + 2 < I.size(); i += 3) {
				part.idx.push_back(base + I[i]);
				part.idx.push_back(base + I[flip ? i + 2 : i + 1]);
				part.idx.push_back(base + I[flip ? i + 1 : i + 2]);
			}
			if (N.empty()) {     // flat-ish normals from the faces
				for (size_t i = 0; i + 2 < I.size(); i += 3) {
					V& a = part.v[base + I[i]]; V& b = part.v[base + I[i + 1]]; V& c = part.v[base + I[i + 2]];
					glm::vec3 fn = glm::cross(b.p - a.p, c.p - a.p);
					a.n += fn; b.n += fn; c.n += fn;
				}
				for (size_t i = base; i < part.v.size(); ++i)
					part.v[i].n = glm::length(part.v[i].n) > 0 ? glm::normalize(part.v[i].n) : glm::vec3(0, 1, 0);
			}
		}
	}
	for (int c : n.children)
		collect(m, c, world, parts);
}

// ---------------------------------------------------------------- textures
static bool writeTexture(const tinygltf::Model& m, int texIndex, const std::string& path, int channel = -1)
{
	if (texIndex < 0 || texIndex >= (int)m.textures.size()) return false;
	int src = m.textures[texIndex].source;
	if (src < 0) return false;
	const tinygltf::Image& im = m.images[src];
	if (im.image.empty() || im.width <= 0) return false;
	int type = im.component == 4 ? CV_8UC4 : im.component == 3 ? CV_8UC3 : im.component == 2 ? CV_8UC2 : CV_8UC1;
	if (im.bits != 8) return false;
	cv::Mat img(im.height, im.width, type, (void*)im.image.data());
	cv::Mat bgr;
	if (channel >= 0) {
		std::vector<cv::Mat> ch;
		cv::split(img, ch);
		cv::Mat c = ch[std::min(channel, (int)ch.size() - 1)];
		cv::merge(std::vector<cv::Mat>{ c, c, c }, bgr);
	} else if (im.component == 4) cv::cvtColor(img, bgr, cv::COLOR_RGBA2BGR);
	else if (im.component == 3) cv::cvtColor(img, bgr, cv::COLOR_RGB2BGR);
	else cv::cvtColor(img, bgr, cv::COLOR_GRAY2BGR);
	int big = std::max(bgr.cols, bgr.rows);
	if (big > 1024) {
		double s = 1024.0 / big;
		cv::resize(bgr, bgr, cv::Size(), s, s, cv::INTER_AREA);
	}
	cv::imwrite(path, bgr, { cv::IMWRITE_JPEG_QUALITY, 92 });
	return true;
}

// keep only the triangles of the largest connected piece
static void keepLargest(Part& p)
{
	std::vector<unsigned> parent(p.v.size());
	std::iota(parent.begin(), parent.end(), 0u);
	std::function<unsigned(unsigned)> find = [&](unsigned x) { while (parent[x] != x) x = parent[x] = parent[parent[x]]; return x; };
	// weld by position first so seams do not split pieces
	std::vector<unsigned> remap(p.v.size());
	meshopt_generateVertexRemap(remap.data(), nullptr, p.v.size(), &p.v[0].p, p.v.size(), sizeof(V));
	for (size_t i = 0; i + 2 < p.idx.size(); i += 3)
		for (int k = 1; k < 3; ++k) {
			unsigned a = find(remap[p.idx[i]]), b = find(remap[p.idx[i + k]]);
			if (a != b) parent[a] = b;
		}
	std::map<unsigned, size_t> count;
	for (size_t i = 0; i < p.idx.size(); i += 3) count[find(remap[p.idx[i]])]++;
	unsigned best = 0; size_t bc = 0;
	for (auto& c : count) if (c.second > bc) { bc = c.second; best = c.first; }
	std::vector<unsigned> out;
	for (size_t i = 0; i + 2 < p.idx.size(); i += 3)
		if (find(remap[p.idx[i]]) == best)
			out.insert(out.end(), { p.idx[i], p.idx[i + 1], p.idx[i + 2] });
	p.idx.swap(out);
}

static void compact(Part& p)
{
	std::vector<unsigned> map(p.v.size(), ~0u);
	std::vector<V> nv;
	for (unsigned& i : p.idx) {
		if (map[i] == ~0u) { map[i] = (unsigned)nv.size(); nv.push_back(p.v[i]); }
		i = map[i];
	}
	p.v.swap(nv);
}

int main(int argc, char** argv)
{
	if (argc < 4) {
		printf("usage: modelprep <scene.gltf|.glb> <out_dir> <name> [--tris N] [--height H | --length L] [--rot X Y Z] [--crop-below F] [--keep-largest]\n");
		return 1;
	}
	std::string in = argv[1], outDir = argv[2], name = argv[3];
	size_t targetTris = 20000;
	float height = 0, length = 0, crop = 0;
	glm::vec3 rot(0);
	bool largest = false;
	for (int i = 4; i < argc; ++i) {
		if (!strcmp(argv[i], "--tris") && i + 1 < argc) targetTris = (size_t)atoi(argv[++i]);
		else if (!strcmp(argv[i], "--height") && i + 1 < argc) height = (float)atof(argv[++i]);
		else if (!strcmp(argv[i], "--length") && i + 1 < argc) length = (float)atof(argv[++i]);
		else if (!strcmp(argv[i], "--crop-below") && i + 1 < argc) crop = (float)atof(argv[++i]);
		else if (!strcmp(argv[i], "--keep-largest")) largest = true;
		else if (!strcmp(argv[i], "--rot") && i + 3 < argc) {
			rot = glm::vec3((float)atof(argv[i + 1]), (float)atof(argv[i + 2]), (float)atof(argv[i + 3]));
			i += 3;
		}
	}

	tinygltf::Model model;
	tinygltf::TinyGLTF loader;
	std::string err, warn;
	bool ok = in.size() > 4 && in.substr(in.size() - 4) == ".glb"
	        ? loader.LoadBinaryFromFile(&model, &err, &warn, in)
	        : loader.LoadASCIIFromFile(&model, &err, &warn, in);
	if (!ok) { printf("cannot load %s: %s\n", in.c_str(), err.c_str()); return 1; }

	glm::mat4 R = glm::rotate(glm::mat4(1), glm::radians(rot.y), glm::vec3(0, 1, 0)) *
	              glm::rotate(glm::mat4(1), glm::radians(rot.x), glm::vec3(1, 0, 0)) *
	              glm::rotate(glm::mat4(1), glm::radians(rot.z), glm::vec3(0, 0, 1));
	std::map<int, Part> parts;
	int scene = model.defaultScene >= 0 ? model.defaultScene : 0;
	if (model.scenes.empty()) { printf("no scene\n"); return 1; }
	for (int n : model.scenes[scene].nodes) collect(model, n, R, parts);

	// bounds
	glm::vec3 lo(1e30f), hi(-1e30f);
	size_t total = 0;
	for (auto& kv : parts) {
		for (const V& v : kv.second.v) { lo = glm::min(lo, v.p); hi = glm::max(hi, v.p); }
		total += kv.second.idx.size() / 3;
	}
	printf("loaded %zu triangles in %zu parts, size %.3f x %.3f x %.3f\n", total, parts.size(), hi.x - lo.x, hi.y - lo.y, hi.z - lo.z);

	// crop the lowest part (e.g. scanned ground under an animal)
	if (crop > 0) {
		float cut = lo.y + crop * (hi.y - lo.y);
		for (auto& kv : parts) {
			Part& p = kv.second;
			std::vector<unsigned> keep;
			for (size_t i = 0; i + 2 < p.idx.size(); i += 3)
				if (p.v[p.idx[i]].p.y > cut || p.v[p.idx[i + 1]].p.y > cut || p.v[p.idx[i + 2]].p.y > cut)
					keep.insert(keep.end(), { p.idx[i], p.idx[i + 1], p.idx[i + 2] });
			p.idx.swap(keep);
		}
	}
	if (largest)
		for (auto& kv : parts) keepLargest(kv.second);

	// simplify every part by the same ratio
	total = 0;
	for (auto& kv : parts) total += kv.second.idx.size() / 3;
	float ratio = total > targetTris ? (float)targetTris / total : 1.0f;
	for (auto& kv : parts) {
		Part& p = kv.second;
		if (p.idx.empty()) continue;
		// weld identical vertices so the simplifier sees one surface
		std::vector<unsigned> remap(p.v.size());
		size_t uniq = meshopt_generateVertexRemap(remap.data(), p.idx.data(), p.idx.size(), p.v.data(), p.v.size(), sizeof(V));
		std::vector<V> nv(uniq);
		meshopt_remapVertexBuffer(nv.data(), p.v.data(), p.v.size(), sizeof(V), remap.data());
		meshopt_remapIndexBuffer(p.idx.data(), p.idx.data(), p.idx.size(), remap.data());
		p.v.swap(nv);
		if (ratio < 1) {
			size_t target = std::max<size_t>(3, (size_t)(p.idx.size() * ratio) / 3 * 3);
			std::vector<unsigned> out(p.idx.size());
			float e = 0;
			size_t n = meshopt_simplify(out.data(), p.idx.data(), p.idx.size(), &p.v[0].p.x, p.v.size(), sizeof(V), target, 0.05f, 0, &e);
			if (n > target * 1.5) {          // topology blocks it: be less careful
				n = meshopt_simplifySloppy(out.data(), p.idx.data(), p.idx.size(), &p.v[0].p.x, p.v.size(), sizeof(V), target, 0.05f, &e);
			}
			out.resize(n);
			p.idx.swap(out);
		}
		compact(p);
	}

	// place: centered in x / z, standing on y = 0, scaled to meters
	lo = glm::vec3(1e30f); hi = glm::vec3(-1e30f);
	total = 0;
	for (auto& kv : parts) {
		for (const V& v : kv.second.v) { lo = glm::min(lo, v.p); hi = glm::max(hi, v.p); }
		total += kv.second.idx.size() / 3;
	}
	float s = 1;
	if (height > 0) s = height / std::max(hi.y - lo.y, 1e-6f);
	else if (length > 0) s = length / std::max(hi.z - lo.z, 1e-6f);
	glm::vec3 c((lo.x + hi.x) * 0.5f, lo.y, (lo.z + hi.z) * 0.5f);
	for (auto& kv : parts)
		for (V& v : kv.second.v) v.p = (v.p - c) * s;

	// write
	std::string meshPath = outDir + "/" + name + ".mesh";
	FILE* f = fopen(meshPath.c_str(), "wb");
	if (!f) { printf("cannot write %s\n", meshPath.c_str()); return 1; }
	unsigned magic = 0x4853454D, count = 0;   // "MESH"
	for (auto& kv : parts) if (!kv.second.idx.empty()) ++count;
	fwrite(&magic, 4, 1, f);
	fwrite(&count, 4, 1, f);
	int pi = 0;
	for (auto& kv : parts) {
		Part& p = kv.second;
		if (p.idx.empty()) continue;
		float color[4] = { 1, 1, 1, 1 }, metal = 0, rough = 0.6f;
		unsigned flags = 0;      // 1 albedo, 2 normal, 4 rough
		std::string prefix = outDir + "/" + name + "_" + std::to_string(pi);
		if (p.material >= 0) {
			const tinygltf::Material& mat = model.materials[p.material];
			const auto& pbr = mat.pbrMetallicRoughness;
			for (int k = 0; k < 4; ++k) color[k] = (float)pbr.baseColorFactor[k];
			metal = (float)pbr.metallicFactor;
			rough = (float)pbr.roughnessFactor;
			if (writeTexture(model, pbr.baseColorTexture.index, prefix + "_albedo.jpg")) flags |= 1;
			if (writeTexture(model, mat.normalTexture.index, prefix + "_normal.jpg")) flags |= 2;
			if (writeTexture(model, pbr.metallicRoughnessTexture.index, prefix + "_rough.jpg", 1)) flags |= 4;  // G = roughness
		}
		unsigned nv = (unsigned)p.v.size(), ni = (unsigned)p.idx.size();
		fwrite(&nv, 4, 1, f);
		fwrite(&ni, 4, 1, f);
		fwrite(color, 4, 4, f);
		fwrite(&metal, 4, 1, f);
		fwrite(&rough, 4, 1, f);
		fwrite(&flags, 4, 1, f);
		fwrite(p.v.data(), sizeof(V), nv, f);
		fwrite(p.idx.data(), 4, ni, f);
		printf("part %d: %u triangles, color (%.2f %.2f %.2f), textures %s%s%s\n", pi, ni / 3, color[0], color[1], color[2],
		       flags & 1 ? "albedo " : "", flags & 2 ? "normal " : "", flags & 4 ? "rough" : "");
		++pi;
	}
	fclose(f);
	printf("wrote %s: %zu triangles, size %.2f x %.2f x %.2f m\n", meshPath.c_str(), total,
	       (hi.x - lo.x) * s, (hi.y - lo.y) * s, (hi.z - lo.z) * s);
	return 0;
}
