#pragma once

#include "motor/RenderBackend.hpp"
#include "FontSession.hpp"

#include <map>
#include <string>

namespace motor
{

class SDLRenderBackend : public RenderBackend
{
    using Texture = std::unique_ptr<SDL_Texture, decltype(&SDL_DestroyTexture)>;
    std::unique_ptr<SDL_Renderer, decltype(&SDL_DestroyRenderer)> m_renderer;
    FontSession m_fontSession;
    RenderView m_worldView;
    std::map<std::string, Texture> m_textures;
    std::map<std::string, Font> m_fonts;

    SDL_Texture* getTexture(const TextureHandle& texture) const;
    TTF_Font* getFont(const std::string& name) const;

public:
    explicit SDLRenderBackend(SDL_Window* window);

    void loadTexture(const std::string& name, const std::string& path) override;
    TextureSize textureSize(const TextureHandle& texture) const override;
    void loadFont(const std::string& name, const std::string& path,
                  int size) override;

    void onWindowResized(int width, int height) override;
    void beginFrame(Color clearColor) override;
    void endFrame() override;

    void setWorldView(const RenderView& view) override;
    void drawSprite(const SpriteDrawCommand& command) override;
    void drawWorldSprite(const WorldSpriteDrawCommand& command) override;
    void drawRect(const RectF& rect, Color color) override;
    void drawWorldRect(const RectF& rect, Color color) override;
    void fillRect(const RectF& rect, Color color) override;
    void fillWorldRect(const RectF& rect, Color color) override;
    void drawText(const TextDrawCommand& command) override;
    void drawWorldText(const WorldTextDrawCommand& command) override;
};

} // namespace motor
