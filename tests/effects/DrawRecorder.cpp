#include "stdafx.h"

#include "DrawRecorder.h"

#include "Render/Effects/EffectDraw.h"
#include "Render/Effects/ZzzEffect.h"
#include "Render/Models/ModelDraw.h"
#include "Render/Models/ZzzBMD.h"
#include "Render/Renderer/MuRenderer.h"
#include "Render/Textures/ZzzOpenglUtil.h"

#include "doctest.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <span>
#include <string>
#include <vector>

namespace DrawRecorder
{
namespace
{
using EffectRecorder::Record;
using namespace Render::EffectDrawing;
using Render::ModelDrawing::MeshDraw;
using Render::ModelDrawing::ModelDrawer;
using Render::ModelDrawing::ShadowDraw;

// The most meshes a stand-in model has: more than any effect model the catalogue names parts of.
constexpr int StandInMeshCount = 64;

// Writes values as text the same way on every platform: floats to nine significant digits, as the lifetime records
// do, and long runs of values as a digest of that text.
class Line
{
public:
    explicit Line(const char* kind) : m_text(kind) {}

    Line& operator()(const char* name, float value)
    {
        char text[32];
        std::snprintf(text, sizeof(text), "%.9g", value);
        return Field(name, text);
    }
    Line& operator()(const char* name, int value)
    {
        return Field(name, std::to_string(value));
    }
    Line& operator()(const char* name, bool value)
    {
        return Field(name, value ? "true" : "false");
    }
    Line& operator()(const char* name, const float* values, int count)
    {
        std::string text;
        for (int i = 0; i < count; ++i)
        {
            char number[32];
            std::snprintf(number, sizeof(number), i == 0 ? "%.9g" : ",%.9g", values[i]);
            text += number;
        }
        return Field(name, text);
    }
    // Many floats, as the digest of their text.
    Line& Digest(const char* name, const float* values, std::size_t count)
    {
        std::uint64_t hash = 1469598103934665603ull;
        char number[32];
        for (std::size_t i = 0; i < count; ++i)
        {
            const int length = std::snprintf(number, sizeof(number), "%.9g;", values[i]);
            for (int c = 0; c < length; ++c)
                hash = (hash ^ static_cast<unsigned char>(number[c])) * 1099511628211ull;
        }
        char text[24];
        std::snprintf(text, sizeof(text), "%016llx", static_cast<unsigned long long>(hash));
        return Field(name, text);
    }

    std::string Take()
    {
        return std::move(m_text);
    }

private:
    std::string m_text;

    Line& Field(const char* name, const std::string& value)
    {
        m_text += ' ';
        m_text += name;
        m_text += '=';
        m_text += value;
        return *this;
    }
};

const char* NameOf(Blend blend)
{
    switch (blend)
    {
    case Blend::Unchanged:
        return "unchanged";
    case Blend::Off:
        return "off";
    case Blend::AlphaTest:
        return "alphaTest";
    case Blend::AlphaTestKeepDepthMask:
        return "alphaTestKeepDepthMask";
    case Blend::Glow:
        return "glow";
    case Blend::Subtract:
        return "subtract";
    case Blend::Blend2:
        return "blend2";
    case Blend::Blend3:
        return "blend3";
    }
    return "?";
}

const char* NameOf(Toggle toggle)
{
    switch (toggle)
    {
    case Toggle::Unchanged:
        return "unchanged";
    case Toggle::On:
        return "on";
    case Toggle::Off:
        return "off";
    }
    return "?";
}

// Every draw of the frame, in the order the passes made them.
class Draws
{
public:
    void Add(std::string line)
    {
        m_lines.push_back(std::move(line));
    }

    void MoveTo(Record& record, const std::string& prefix)
    {
        for (std::size_t i = 0; i < m_lines.size(); ++i)
            record.push_back({prefix + "draw." + std::to_string(i), std::move(m_lines[i])});
        m_lines.clear();
    }

private:
    std::vector<std::string> m_lines;
};

std::string Describe(const EffectState& state)
{
    std::string text = std::string(" blend=") + NameOf(state.blend) + " depthTest=" + NameOf(state.depthTest) +
                       " depthMask=" + NameOf(state.depthMask) + " additiveTexture=" + NameOf(state.additiveTexture);
    text += " stateTexture=" + std::to_string(state.texture);
    return text;
}

// The vertices' count, and a digest of their positions, texture coordinates and colors.
std::string Describe(std::span<const mu::Vertex3D> vertices)
{
    std::uint64_t hash = 1469598103934665603ull;
    char text[160];
    for (const mu::Vertex3D& vertex : vertices)
    {
        const int length = std::snprintf(text, sizeof(text), "%.9g,%.9g,%.9g,%.9g,%.9g,%08x;", vertex.x, vertex.y,
                                         vertex.z, vertex.u, vertex.v, static_cast<unsigned>(vertex.color));
        for (int c = 0; c < length; ++c)
            hash = (hash ^ static_cast<unsigned char>(text[c])) * 1099511628211ull;
    }
    char digest[24];
    std::snprintf(digest, sizeof(digest), "%016llx", static_cast<unsigned long long>(hash));
    return " vertices=" + std::to_string(vertices.size()) + " of=" + digest;
}

class RecordingEffectDrawer final : public EffectDrawer
{
public:
    explicit RecordingEffectDrawer(Draws& draws) : m_draws(draws) {}

    void SetState(const EffectState& state) override
    {
        m_draws.Add("state" + Describe(state));
    }

    void DrawSprite(const SpriteDraw& draw) override
    {
        m_draws.Add(
            Line("sprite")("texture", draw.texture)("position", draw.position, 3)("width", draw.width)(
                "height", draw.height)("light", draw.light, 3)("rotation", draw.rotation)("u", draw.u)("v", draw.v)(
                "uWidth", draw.uWidth)("vHeight", draw.vHeight)("bloomExcluded", draw.bloomExcluded)
                .Take() +
            Describe(draw.state));
    }

    void DrawQuads(const QuadsDraw& draw) override
    {
        m_draws.Add(Line("quads")("texture", static_cast<int>(draw.texture))("triangles", draw.triangles).Take() +
                    Describe(draw.vertices));
    }

    void DrawDecal(const DecalDraw& draw) override
    {
        m_draws.Add(Line("decal")("texture", draw.texture)("x", draw.x)("y", draw.y)("sizeX", draw.sizeX)(
                        "sizeY", draw.sizeY)("light", draw.light, 3)("rotation", draw.rotation)("alpha", draw.alpha)(
                        "height", draw.height)("water", draw.water)
                        .Take());
    }

    void DrawCircle(const CircleDraw& draw) override
    {
        m_draws.Add(Line("circle")("texture", draw.texture)("position", draw.position, 3)(
                        "scaleBottom", draw.scaleBottom)("scaleTop", draw.scaleTop)("height", draw.height)(
                        "rotation", draw.rotation)("lightTop", draw.lightTop)("textureV", draw.textureV)
                        .Take());
    }

    void DrawPlane(const PlaneDraw& draw) override
    {
        m_draws.Add(Line("plane")("position", draw.position, 3)("rotation", &draw.rotation[0][0],
                                                                12)("width", draw.width)("height", draw.height)
                        .Take());
    }

private:
    Draws& m_draws;
};

class RecordingModelDrawer final : public ModelDrawer
{
public:
    RecordingModelDrawer(Draws& draws, const BMD* models) : m_draws(draws), m_models(models) {}

    void DrawMesh(const MeshDraw& draw) override
    {
        // Code finds the mesh it draws by part name. A model the recording did not load is a stand-in with no part
        // names, so the name finds nothing and the draw records as if the game drew nothing there.
        CHECK_MESSAGE(!(draw.mesh < 0 && draw.model != nullptr && draw.model->PartNames.empty()),
                      "model " << ModelOf(draw.model)
                               << " is a stand-in its draw code names a part of; add its file to "
                                  "NamedEffectModelFiles (tests/effects/EffectTestData.cpp)");
        Line line("mesh");
        line("model", ModelOf(draw.model))("mesh", draw.mesh)("flags", draw.flags)("alpha", draw.alpha)(
            "blendMesh", draw.blendMesh)("blendMeshAlpha", draw.blendMeshAlpha)("blendMeshU", draw.blendMeshU)(
            "blendMeshV", draw.blendMeshV)("texture", draw.texture)("light", draw.bodyLight, 3)(
            "origin", draw.bodyOrigin, 3)("scale", draw.bodyScale)("lightEnable", draw.lightEnable)(
            "hideSkin", draw.hideSkin)("streamMesh", static_cast<int>(draw.streamMesh))("lod", draw.lod);
        Skin(line, draw.model, draw.skin);
        m_draws.Add(line.Take());
    }

    void DrawShadow(const ShadowDraw& draw) override
    {
        Line line("shadow");
        line("model", ModelOf(draw.model))("blendMesh", draw.blendMesh)("hiddenMesh", draw.hiddenMesh)(
            "startMesh", draw.startMesh)("endMesh", draw.endMesh)("clothes", static_cast<int>(draw.clothes.size()))(
            "alpha", draw.alpha)("shearX", draw.shearX)("shearHeight", draw.shearHeight)("axisAngle", draw.axisAngle)(
            "flatStrength", draw.flatStrength)("lightCasts", draw.lightCastCount)("origin", draw.bodyOrigin, 3)(
            "scale", draw.bodyScale)("lod", draw.lod);
        Skin(line, draw.model, draw.skin);
        m_draws.Add(line.Take());
    }

private:
    Draws& m_draws;
    const BMD* m_models;

    int ModelOf(const BMD* model) const
    {
        const std::ptrdiff_t index = model - m_models;
        return index >= 0 && index < MAX_MODELS ? static_cast<int>(index) : -1;
    }

    static void Skin(Line& line, const BMD* model, const Render::ModelDrawing::ModelSkin& skin)
    {
        line("boneScale", skin.boneScale)("restPoseScale", skin.restPoseScale)("translate", skin.translate);
        if (skin.bones == nullptr || model == nullptr)
        {
            line("bones", 0);
            return;
        }
        const int count = model->NumBones;
        line("bones", count).Digest("boneMatrices", &skin.bones[0][0][0], static_cast<std::size_t>(count) * 12);
    }
};

// Draw calls that reach the renderer without going through a drawer.
class RecordingRenderer final : public mu::IMuRenderer
{
public:
    explicit RecordingRenderer(Draws& draws) : m_draws(draws) {}

    void RenderQuad2D(std::span<const mu::Vertex2D> vertices, std::uint32_t texture) override
    {
        m_draws.Add("renderer.quad2D texture=" + std::to_string(texture) +
                    " vertices=" + std::to_string(vertices.size()));
    }
    void RenderTriangles(std::span<const mu::Vertex3D> vertices, std::uint32_t texture) override
    {
        Primitive("triangles", vertices, texture);
    }
    void RenderQuad3D(std::span<const mu::Vertex3D> vertices, std::uint32_t texture) override
    {
        Primitive("quad3D", vertices, texture);
    }
    void RenderQuadStrip(std::span<const mu::Vertex3D> vertices, std::uint32_t texture) override
    {
        Primitive("quadStrip", vertices, texture);
    }
    void RenderLines(std::span<const mu::Vertex3D> vertices, std::uint32_t texture) override
    {
        Primitive("lines", vertices, texture);
    }
    void SetBlendMode(mu::BlendMode mode) override
    {
        m_draws.Add("renderer.blend " + std::to_string(static_cast<int>(mode)));
    }
    void DisableBlend() override
    {
        m_draws.Add("renderer.disableBlend");
    }
    void SetDepthTest(bool on) override
    {
        m_draws.Add(std::string("renderer.depthTest ") + (on ? "on" : "off"));
    }
    void SetFog(const mu::FogParams&) override {}
    void BeginScene(int, int, int, int) override {}
    void EndScene() override {}
    void Begin2DPass() override {}
    void End2DPass() override {}
    void ClearScreen() override {}

private:
    Draws& m_draws;

    void Primitive(const char* name, std::span<const mu::Vertex3D> vertices, std::uint32_t texture)
    {
        m_draws.Add(std::string("renderer.") + name + " texture=" + std::to_string(texture) + Describe(vertices));
    }
};

// The render state the legacy Enable* wrappers keep, so they skip calls that would change nothing: each frame starts
// from the same state, so its calls do not depend on what an earlier recording left. The state before comes back.
class PinnedRenderState
{
public:
    PinnedRenderState()
        : m_texture(TextureEnable), m_depthTest(DepthTestEnable), m_cullFace(CullFaceEnable),
          m_depthMask(DepthMaskEnable), m_alphaTest(AlphaTestEnable), m_blend(AlphaBlendType)
    {
        TextureEnable = true;
        DepthTestEnable = true;
        CullFaceEnable = true;
        DepthMaskEnable = true;
        AlphaTestEnable = false;
        AlphaBlendType = 0;
    }

    ~PinnedRenderState()
    {
        TextureEnable = m_texture;
        DepthTestEnable = m_depthTest;
        CullFaceEnable = m_cullFace;
        DepthMaskEnable = m_depthMask;
        AlphaTestEnable = m_alphaTest;
        AlphaBlendType = m_blend;
    }

    PinnedRenderState(const PinnedRenderState&) = delete;
    PinnedRenderState& operator=(const PinnedRenderState&) = delete;

private:
    bool m_texture;
    bool m_depthTest;
    bool m_cullFace;
    bool m_depthMask;
    bool m_alphaTest;
    int m_blend;
};

// Every model slot with meshes that hold nothing while the frame draws, so RenderObject draws an effect's model as it
// draws a loaded one. The move keeps the slots as they were: what code reads of a model while it moves stays the same.
class StandInMeshes
{
public:
    explicit StandInMeshes(BMD* models) : m_models(models)
    {
        m_meshes = std::make_unique<Mesh_t[]>(StandInMeshCount);
        for (int i = 0; i < StandInMeshCount; ++i)
        {
            std::memset(static_cast<void*>(&m_meshes[i]), 0, sizeof(Mesh_t));
            std::construct_at(&m_meshes[i]);
        }
        for (int i = 0; i < MAX_MODELS; ++i)
        {
            BMD& model = m_models[i];
            if (model.Meshs != nullptr)
                continue;
            m_counts.push_back({i, model.NumMeshs});
            model.Meshs = m_meshes.get();
            if (model.NumMeshs == 0)
                model.NumMeshs = 1;
        }
    }

    ~StandInMeshes()
    {
        for (const auto& [index, count] : m_counts)
        {
            m_models[index].Meshs = nullptr;
            m_models[index].NumMeshs = count;
        }
    }

    StandInMeshes(const StandInMeshes&) = delete;
    StandInMeshes& operator=(const StandInMeshes&) = delete;

private:
    struct Count
    {
        int index;
        short count;
    };
    BMD* m_models;
    std::unique_ptr<Mesh_t[]> m_meshes;
    std::vector<Count> m_counts;
};
} // namespace

void DrawFrame(Record* record, const std::string& prefix)
{
    Draws draws;
    RecordingEffectDrawer effects(draws);
    RecordingModelDrawer models(draws, Models);
    RecordingRenderer renderer(draws);
    StandInMeshes standIns(Models);
    PinnedRenderState state;
    SetEffectDrawer(&effects);
    Render::ModelDrawing::SetModelDrawer(&models);
    mu::SetRendererOverride(&renderer);

    CullEffects();
    RenderEffectShadows();
    RenderJoints();
    RenderEffects();
    RenderBlurs();
    BeginSprite();
    RenderSprites();
    RenderParticles();
    RenderPoints();
    EndSprite();
    RenderAfterEffects();

    mu::SetRendererOverride(nullptr);
    Render::ModelDrawing::SetModelDrawer(nullptr);
    SetEffectDrawer(nullptr);
    if (record != nullptr)
        draws.MoveTo(*record, prefix);
}
} // namespace DrawRecorder
