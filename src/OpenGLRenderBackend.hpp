#pragma once

#include "motor/RenderBackend.hpp"
#include "motor/Renderer3D.hpp"
#include "OpenGLGlyphAtlas.hpp"
#include "OpenGLSpriteBatch.hpp"
#include "FontSession.hpp"

#include <glad/glad.h>

#include <map>
#include <optional>
#include <string>

namespace motor
{

class OpenGLRenderBackend : public RenderBackend, public Renderer3D
{
    struct OpenGLTexture
    {
        unsigned int id = 0;
        TextureSize size;
    };

    SDL_Window* m_window; // Borrowed from Engine, outlives the context.
    // Reverse destruction releases GL objects before fonts and the context.
    std::unique_ptr<SDL_GLContextState, decltype(&SDL_GL_DestroyContext)> m_context;
    std::optional<FontSession> m_fontSession;
    int m_width = 1;
    int m_height = 1;
    RenderView m_worldView;
    OpenGLSpriteBatch m_spriteBatch;
    unsigned int m_overlayProgram = 0;
    unsigned int m_overlayVertexArray = 0;
    unsigned int m_overlayVertexBuffer = 0;
    int m_overlayScreenSizeUniform = -1;
    int m_overlayCenterUniform = -1;
    int m_overlayColorUniform = -1;
    int m_overlayCenterAlphaUniform = -1;
    int m_overlayEdgeAlphaUniform = -1;
    int m_overlayPulseUniform = -1;
    std::map<std::string, OpenGLTexture> m_textures;
    std::map<std::string, Font> m_fonts;
    std::map<std::string, OpenGLGlyphAtlas> m_fontAtlases;
    struct PassState
    {
        GLint viewport[4]{};
        GLint depthFunction = GL_LESS;
        GLboolean depthWrite = GL_TRUE;
        GLdouble clearDepth = 1.0;
        GLboolean depthTest = GL_FALSE;
    };
    PassState m_savedPassState;
    bool m_passOpen = false;

    const OpenGLTexture& getTexture(const TextureHandle& texture) const;
    TTF_Font* getFont(const std::string& name) const;
    const OpenGLGlyphAtlas& getFontAtlas(const std::string& name) const;
    void drawTextImpl(const std::string& text, const std::string& fontName,
                      const RectF& dst, Color color,
                      OpenGLRenderSpace renderSpace);

public:
    explicit OpenGLRenderBackend(SDL_Window* window);
    ~OpenGLRenderBackend() override;

    void loadTexture(const std::string& name, const std::string& path) override;
    TextureSize textureSize(const TextureHandle& texture) const override;
    void loadFont(const std::string& name, const std::string& path,
                  int size) override;

    void onWindowResized(int width, int height) override;
    void beginFrame(Color clearColor) override;
    void endFrame() override;
    void beginPass() override;
    void endPass() override;

    void setWorldView(const RenderView& view) override;
    void drawSprite(const SpriteDrawCommand& command) override;
    void drawWorldSprite(const WorldSpriteDrawCommand& command) override;
    void drawRect(const RectF& rect, Color color) override;
    void drawWorldRect(const RectF& rect, Color color) override;
    void fillRect(const RectF& rect, Color color) override;
    void fillWorldRect(const RectF& rect, Color color) override;
    void drawText(const TextDrawCommand& command) override;
    void drawWorldText(const WorldTextDrawCommand& command) override;
    void drawScreenRadialGradient(Color color, float centerAlpha,
                                  float edgeAlpha, float pulse,
                                  float centerXRatio,
                                  float centerYRatio) override;
};

} // namespace motor
