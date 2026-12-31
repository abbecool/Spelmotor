#include <motor/Engine.hpp>
#include <motor/Camera3D.hpp>
#include <motor/Components3D.hpp>
#include <motor/render3d/Geometry3D.hpp>
#include <motor/render3d/ShadowCoverage3D.hpp>
#include "test_require.hpp"
#include "test_framebuffer.hpp"

#include <glad/glad.h>
#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>
#include <limits>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

static_assert(requires(motor::Engine& engine) {
    engine.renderer3D().beginPass();
    engine.renderer3D().endPass();
    engine.renderer3D().beginShadowDepthPass(motor::Mat4::identity());
    engine.renderer3D().drawShadowDepth(motor::MeshHandle{}, motor::Mat4::identity());
    engine.renderer3D().endShadowDepthPass();
    engine.renderer3D().drawShadowDepthPreview(0, 0, 32, 32);
    engine.renderer3D().shadowDepthTargetSize();
});

namespace
{
struct PassState
{
    bool depthTest;
    GLint depthFunction;
    GLboolean depthWrite;
    GLdouble clearDepth;
    bool scissorTest;
    bool cullFace;
    bool blend;
};

void requirePassState(const std::string& scenario, const PassState& expected)
{
    const auto require = [&scenario](bool condition, const char* state) {
        if (!condition)
            throw std::runtime_error(scenario + ": " + state);
    };
    require((glIsEnabled(GL_DEPTH_TEST) == GL_TRUE) == expected.depthTest,
            "depth-test state mismatch");
    GLint actualFunction = 0;
    GLboolean actualWrite = GL_FALSE;
    GLdouble actualClear = 0;
    glGetIntegerv(GL_DEPTH_FUNC, &actualFunction);
    glGetBooleanv(GL_DEPTH_WRITEMASK, &actualWrite);
    glGetDoublev(GL_DEPTH_CLEAR_VALUE, &actualClear);
    require(actualFunction == expected.depthFunction, "depth-function mismatch");
    require(actualWrite == expected.depthWrite, "depth-write mismatch");
    require(std::abs(actualClear - expected.clearDepth) < 0.00001,
            "clear-depth mismatch");
    require((glIsEnabled(GL_SCISSOR_TEST) == GL_TRUE) == expected.scissorTest,
            "scissor-state mismatch");
    require((glIsEnabled(GL_CULL_FACE) == GL_TRUE) == expected.cullFace,
            "cull-state mismatch");
    require((glIsEnabled(GL_BLEND) == GL_TRUE) == expected.blend,
            "blend-state mismatch");
}

void requireViewport(const GLint (&expected)[4], const std::string& scenario)
{
    GLint actual[4]{};
    glGetIntegerv(GL_VIEWPORT, actual);
    if (!std::equal(std::begin(expected), std::end(expected), std::begin(actual)))
        throw std::runtime_error(scenario);
}

using test::framebuffer::Image;
using test::framebuffer::drawableSize;
using test::framebuffer::readPixels;

Image drawFrame(motor::Engine& engine, bool withPass)
{
    engine.beginFrame({17, 29, 43, 255});
    if (withPass)
    {
        engine.renderer3D().beginPass();
        engine.renderer3D().endPass();
    }
    engine.renderer().fillRect({8, 8, 80, 60}, {220, 40, 90, 255});
    engine.renderer().fillRect({95, 10, 30, 45}, {30, 200, 80, 255});
    engine.endFrame();

    const auto [width, height] = drawableSize();
    return readPixels(width, height, GL_FRONT);
}

Image drawBoxes(motor::Engine& engine,
                                     motor::Renderer3D& renderer,
                                     motor::MeshHandle box,
                                     const motor::Camera3D& camera)
{
    renderer.setCamera(camera);
    engine.beginFrame({17, 29, 43, 255});
    renderer.beginPass();
    renderer.draw(box, motor::Mat4::translation({-0.8f, 0.0f, -3.0f}));
    motor::CTransform3D transform;
    transform.position = {0.8f, 0.0f, -4.0f};
    transform.rotation = motor::Quaternion::fromAxisAngleDegrees(
        {0.0f, 1.0f, 0.0f}, 28.0f);
    renderer.draw(box, transform);
    renderer.endPass();
    const auto [width, height] = drawableSize();
    auto image = readPixels(width, height, GL_BACK);
    engine.endFrame();
    return image;
}

Image drawMaterial(motor::Engine& engine, motor::Renderer3D& renderer,
                   motor::MeshHandle mesh, const motor::Material3D& material,
                   const motor::Mat4& model)
{
    engine.beginFrame({17, 29, 43, 255});
    renderer.beginPass();
    renderer.draw(mesh, model, material);
    renderer.endPass();
    const auto [width, height] = drawableSize();
    auto image = readPixels(width, height, GL_BACK);
    engine.endFrame();
    return image;
}

Image drawShadowPreview(motor::Engine& engine, motor::Renderer3D& renderer,
                        const motor::Mat4& lightViewProjection,
                        motor::MeshHandle plane, motor::MeshHandle box)
{
    renderer.beginShadowDepthPass(lightViewProjection);
    renderer.drawShadowDepth(plane,
                             motor::Mat4::scale({6.0f, 1.0f, 6.0f}));
    renderer.drawShadowDepth(
        box, motor::Mat4::translation({0.0f, 1.0f, 0.0f}));
    renderer.endShadowDepthPass();

    renderer.setCamera(motor::Camera3D{});
    engine.beginFrame({17, 29, 43, 255});
    renderer.beginPass();
    renderer.drawShadowDepthPreview(8, 8, 96, 96);
    renderer.endPass();
    const auto [width, height] = drawableSize();
    auto image = readPixels(width, height, GL_BACK);
    engine.endFrame();
    return image;
}

motor::Mat4 directionalProjection(float halfExtent, float nearPlane,
                                  float farPlane)
{
    motor::Mat4 projection;
    projection.elements.fill(0.0f);
    projection(0, 0) = 1.0f / halfExtent;
    projection(1, 1) = 1.0f / halfExtent;
    projection(2, 2) = -2.0f / (farPlane - nearPlane);
    projection(2, 3) = -(farPlane + nearPlane) / (farPlane - nearPlane);
    projection(3, 3) = 1.0f;
    return projection;
}

void requireSameImageDimensions(const Image& first, const Image& second)
{
    test::require(first.width == second.width && first.height == second.height &&
                      first.pixels.size() == second.pixels.size(),
                  "framebuffer comparisons require equal image dimensions");
}

std::size_t countDifferentPixels(const Image& first, const Image& second,
                                 int x, int y, int width, int height)
{
    requireSameImageDimensions(first, second);
    std::size_t changed = 0;
    for (int row = y; row < y + height; ++row)
        for (int column = x; column < x + width; ++column)
        {
            const auto offset = static_cast<std::size_t>(
                (row * first.width + column) * 4);
            if (!std::equal(first.pixels.begin() + offset,
                            first.pixels.begin() + offset + 3,
                            second.pixels.begin() + offset))
                ++changed;
        }
    return changed;
}

motor::Geometry3D makeRidgeGeometry()
{
    constexpr motor::Color ridgeColor{155, 110, 75, 255};
    motor::Geometry3D ridge;
    ridge.vertices = {
        {{-0.65f, 0.0f, -4.0f}, ridgeColor},
        {{0.0f, 1.5f, -4.0f}, ridgeColor},
        {{0.65f, 0.0f, -4.0f}, ridgeColor},
        {{-0.65f, 0.0f, 4.0f}, ridgeColor},
        {{0.0f, 1.5f, 4.0f}, ridgeColor},
        {{0.65f, 0.0f, 4.0f}, ridgeColor}};
    ridge.indices = {0, 3, 4, 0, 4, 1,
                     1, 4, 5, 1, 5, 2,
                     0, 1, 2, 3, 5, 4};
    return ridge;
}

motor::Geometry3D makeSlopedReceiverGeometry()
{
    constexpr motor::Color receiverColor{210, 210, 210, 255};
    motor::Geometry3D slope;
    slope.vertices = {
        {{-6.0f, 2.1f, -6.0f}, receiverColor},
        {{6.0f, -2.1f, -6.0f}, receiverColor},
        {{6.0f, -2.1f, 6.0f}, receiverColor},
        {{-6.0f, 2.1f, 6.0f}, receiverColor}};
    slope.indices = {0, 3, 2, 0, 2, 1};
    return slope;
}

Image renderShadowReceiver(motor::Engine& engine, motor::Renderer3D& renderer,
                           motor::MeshHandle receiver, motor::MeshHandle caster,
                           const motor::Mat4& casterModel,
                           bool includeCasterInShadowMap,
                           const motor::Material3D& material,
                           motor::Vec3 lightPosition = {10.0f, 3.0f, 0.0f},
                           motor::Mat4 receiverModel =
                               motor::Mat4::scale({12.0f, 1.0f, 12.0f}))
{
    motor::Camera3D light;
    light.setPosition(lightPosition);
    light.lookAt({0.0f, 0.0f, 0.0f});
    const auto lightViewProjection =
        directionalProjection(12.0f, 0.1f, 40.0f) * light.viewMatrix();
    renderer.beginShadowDepthPass(lightViewProjection);
    renderer.drawShadowDepth(receiver, receiverModel);
    if (includeCasterInShadowMap)
        renderer.drawShadowDepth(caster, casterModel);
    renderer.endShadowDepthPass();

    motor::Camera3D camera;
    camera.setPosition({0.0f, 5.0f, 10.0f});
    camera.setPerspective(24.0f, 0.1f, 100.0f);
    camera.lookAt({0.0f, 0.0f, 0.0f});
    renderer.setCamera(camera);
    engine.beginFrame({17, 29, 43, 255});
    renderer.beginPass();
    renderer.draw(receiver, receiverModel, material);
    renderer.endPass();
    const auto [width, height] = drawableSize();
    auto image = readPixels(width, height, GL_BACK);
    engine.endFrame();
    return image;
}

std::size_t countPartialShadowPixels(const Image& lit, const Image& shadowed)
{
    requireSameImageDimensions(lit, shadowed);
    std::size_t partial = 0;
    for (std::size_t offset = 0; offset < lit.pixels.size(); offset += 4)
    {
        const float litValue = (lit.pixels[offset] + lit.pixels[offset + 1] +
                                lit.pixels[offset + 2]) / 3.0f;
        const float shadowValue = (shadowed.pixels[offset] +
                                   shadowed.pixels[offset + 1] +
                                   shadowed.pixels[offset + 2]) / 3.0f;
        if (litValue > 25.0f && shadowValue < litValue - 8.0f &&
            shadowValue > litValue * 0.58f &&
            shadowValue < litValue * 0.94f)
            ++partial;
    }
    return partial;
}

std::size_t countDeepShadowPixels(const Image& lit, const Image& shadowed)
{
    requireSameImageDimensions(lit, shadowed);
    std::size_t deep = 0;
    for (std::size_t offset = 0; offset < lit.pixels.size(); offset += 4)
    {
        const float litValue = (lit.pixels[offset] + lit.pixels[offset + 1] +
                                lit.pixels[offset + 2]) / 3.0f;
        const float shadowValue = (shadowed.pixels[offset] +
                                   shadowed.pixels[offset + 1] +
                                   shadowed.pixels[offset + 2]) / 3.0f;
        if (litValue > 25.0f && shadowValue < litValue * 0.72f)
            ++deep;
    }
    return deep;
}

std::uint64_t totalShadowDimming(const Image& lit, const Image& shadowed)
{
    requireSameImageDimensions(lit, shadowed);
    std::uint64_t dimming = 0;
    for (std::size_t offset = 0; offset < lit.pixels.size(); offset += 4)
        for (std::size_t channel = 0; channel < 3; ++channel)
            if (lit.pixels[offset + channel] > shadowed.pixels[offset + channel])
                dimming += lit.pixels[offset + channel] -
                           shadowed.pixels[offset + channel];
    return dimming;
}

Image renderCoverageShadow(motor::Engine& engine, motor::Renderer3D& renderer,
                           motor::MeshHandle plane, motor::MeshHandle box,
                           float viewerZ, bool shadowsEnabled)
{
    const motor::DirectionalShadowCoverage3D coverage;
    const motor::Vec3 viewerPosition{0.0f, 70.0f, viewerZ};
    constexpr motor::Vec3 lightDirection{0.4f, 0.9f, 0.0f};
    const auto lightMatrix = coverage.lightViewProjection(
        viewerPosition, lightDirection);
    const auto receiver = motor::Mat4::scale({150.0f, 1.0f, 150.0f});
    const auto caster = motor::Mat4::translation({0.0f, 10.0f, 0.0f}) *
                        motor::Mat4::scale({10.0f, 20.0f, 10.0f});
    renderer.beginShadowDepthPass(lightMatrix);
    renderer.drawShadowDepth(plane, receiver);
    renderer.drawShadowDepth(box, caster);
    renderer.endShadowDepthPass();

    motor::Camera3D camera;
    camera.setPosition({0.0f, 70.0f, viewerZ + 80.0f});
    camera.setPerspective(60.0f, 0.1f, 800.0f);
    camera.lookAt({0.0f, 0.0f, 0.0f});
    renderer.setCamera(camera);
    motor::Material3D material;
    material.lightingEnabled = true;
    material.shadowsEnabled = shadowsEnabled;
    material.ambient = 0.2f;
    material.directional = 0.8f;
    material.lightDirection = lightDirection;
    engine.beginFrame({17, 29, 43, 255});
    renderer.beginPass();
    renderer.draw(plane, receiver, material);
    renderer.draw(box, caster, material);
    renderer.endPass();
    const auto [width, height] = drawableSize();
    const auto image = readPixels(width, height, GL_BACK);
    engine.endFrame();
    return image;
}

Image renderCoverageFlightPose(motor::Engine& engine,
                               motor::Renderer3D& renderer,
                               motor::MeshHandle plane, motor::MeshHandle box,
                               float viewerZ, float viewerY,
                               bool shadowsEnabled)
{
    const motor::DirectionalShadowCoverage3D coverage;
    constexpr motor::Vec3 lightDirection{0.957826f, 0.287348f, 0.0f};
    const auto lightMatrix = coverage.lightViewProjection(
        {0.0f, viewerY, viewerZ}, lightDirection);
    const auto receiver = motor::Mat4::translation({0.0f, 0.0f, viewerZ}) *
                          motor::Mat4::scale({12.0f, 1.0f, 12.0f});
    const auto caster = motor::Mat4::translation({12.0f, 2.5f, viewerZ}) *
                        motor::Mat4::scale({1.0f, 5.0f, 1.0f});
    renderer.beginShadowDepthPass(lightMatrix);
    renderer.drawShadowDepth(plane, receiver);
    renderer.drawShadowDepth(box, caster);
    renderer.endShadowDepthPass();

    motor::Camera3D camera;
    camera.setPosition({-5.5f, viewerY + 5.0f, viewerZ + 10.0f});
    camera.setPerspective(24.0f, 0.1f, 800.0f);
    camera.lookAt({-5.5f, 0.0f, viewerZ});
    const auto [cameraWidth, cameraHeight] = drawableSize();
    const auto casterNdc =
        (camera.projectionMatrix(cameraWidth, cameraHeight) * camera.viewMatrix())
            .transformPoint({12.0f, 2.5f, viewerZ});
    if (std::abs(casterNdc.x) <= 1.0f)
        throw std::runtime_error(
            "flight fixture caster must remain outside the camera view (x=" +
            std::to_string(casterNdc.x) + ")");
    renderer.setCamera(camera);
    motor::Material3D material;
    material.lightingEnabled = true;
    material.shadowsEnabled = shadowsEnabled;
    material.ambient = 0.2f;
    material.directional = 0.8f;
    material.lightDirection = lightDirection;
    engine.beginFrame({17, 29, 43, 255});
    renderer.beginPass();
    renderer.draw(plane, receiver, material);
    renderer.draw(box, caster, material);
    renderer.endPass();
    const auto [width, height] = drawableSize();
    const auto image = readPixels(width, height, GL_BACK);
    engine.endFrame();
    return image;
}

void testMaterialShadows(motor::Engine& engine, motor::Renderer3D& renderer)
{
    const auto receiver = renderer.createPlane();
    const auto box = renderer.createBox();
    const auto ridge = renderer.createMesh(makeRidgeGeometry());

    motor::Material3D lit;
    lit.tint = {255, 255, 255, 255};
    lit.lightingEnabled = true;
    lit.ambient = 0.25f;
    lit.directional = 0.75f;
    lit.lightDirection = {0.957826f, 0.287348f, 0.0f};

    const auto boxModel = [](float x) {
        return motor::Mat4::translation({x, 1.25f, 0.0f}) *
               motor::Mat4::scale({1.0f, 2.5f, 1.0f});
    };
    motor::Camera3D receiverCamera;
    receiverCamera.setPosition({0.0f, 5.0f, 10.0f});
    receiverCamera.setPerspective(24.0f, 0.1f, 100.0f);
    receiverCamera.lookAt({0.0f, 0.0f, 0.0f});
    const auto [cameraWidth, cameraHeight] = drawableSize();
    const auto cameraViewProjection =
        receiverCamera.projectionMatrix(cameraWidth, cameraHeight) *
        receiverCamera.viewMatrix();
    const auto casterNdc = cameraViewProjection.transformPoint(
        {6.0f, 1.25f, 0.0f});
    const auto receiverNdc = cameraViewProjection.transformPoint(
        {-2.3f, 0.0f, 0.0f});
    if (!(std::abs(casterNdc.x) > 1.0f &&
          std::abs(receiverNdc.x) < 1.0f))
        throw std::runtime_error(
            "the shadow fixture must place its caster off camera and receiver in view (caster x=" +
            std::to_string(casterNdc.x) + ", receiver x=" +
            std::to_string(receiverNdc.x) + ")");

    const auto withoutShadows = renderShadowReceiver(
        engine, renderer, receiver, box, boxModel(6.0f), true, lit);
    auto receivingMaterial = lit;
    receivingMaterial.shadowsEnabled = true;
    const auto withOffCameraBox = renderShadowReceiver(
        engine, renderer, receiver, box, boxModel(6.0f), true,
        receivingMaterial);
    test::require(countDifferentPixels(withoutShadows, withOffCameraBox,
                                       0, 0, withoutShadows.width,
                                       withoutShadows.height) > 80,
                  "an off-camera box did not cast onto the visible receiver");
    test::require(countPartialShadowPixels(withoutShadows, withOffCameraBox) > 8,
                  "shadow filtering did not soften the edge without flattening the shadow");

    const auto movedBox = renderShadowReceiver(
        engine, renderer, receiver, box, boxModel(7.5f), true,
        receivingMaterial);
    test::require(countDifferentPixels(withOffCameraBox, movedBox,
                                       0, 0, movedBox.width,
                                       movedBox.height) > 80,
                  "moving an off-camera box did not move its visible shadow");

    const auto noCaster = renderShadowReceiver(
        engine, renderer, receiver, box, boxModel(6.0f), false,
        receivingMaterial);
    const auto selfShadowPixels = countDifferentPixels(
        withoutShadows, noCaster, 0, 0, noCaster.width, noCaster.height);
    if (selfShadowPixels != 0)
        throw std::runtime_error(
            "flat receiver self-shadowed at the shallow light angle (" +
            std::to_string(selfShadowPixels) + " pixels)");
    test::require(countDifferentPixels(noCaster, withOffCameraBox,
                                       0, 0, noCaster.width,
                                       noCaster.height) > 80,
                  "removing a caster did not remove its receiver shadow");

    const auto withRidge = renderShadowReceiver(
        engine, renderer, receiver, ridge,
        motor::Mat4::translation({1.0f, 0.01f, 0.0f}), true,
        receivingMaterial);
    test::require(countDifferentPixels(noCaster, withRidge,
                                       0, 0, noCaster.width,
                                       noCaster.height) > 80,
                  "a synthetic ridge did not cast a shadow on the receiver");

    auto unlitShadowMaterial = receivingMaterial;
    unlitShadowMaterial.lightingEnabled = false;
    const auto unlitWithShadowPreference = renderShadowReceiver(
        engine, renderer, receiver, box, boxModel(6.0f), true,
        unlitShadowMaterial);
    auto unlitMaterial = unlitShadowMaterial;
    unlitMaterial.shadowsEnabled = false;
    const auto unlitWithoutShadows = renderShadowReceiver(
        engine, renderer, receiver, box, boxModel(6.0f), true,
        unlitMaterial);
    test::require(unlitWithShadowPreference.pixels == unlitWithoutShadows.pixels,
                  "unlit material output changed when shadow preference was enabled");

    auto disabledShadows = lit;
    disabledShadows.shadowsEnabled = false;
    const auto disabledOutput = renderShadowReceiver(
        engine, renderer, receiver, box, boxModel(6.0f), true,
        disabledShadows);
    test::require(disabledOutput.pixels == withoutShadows.pixels,
                  "disabled shadow output differed from the lit unshadowed output");

    auto ambientOnly = receivingMaterial;
    ambientOnly.directional = 0.0f;
    const auto ambientWithCaster = renderShadowReceiver(
        engine, renderer, receiver, box, boxModel(6.0f), true, ambientOnly);
    const auto ambientWithoutCaster = renderShadowReceiver(
        engine, renderer, receiver, box, boxModel(6.0f), false, ambientOnly);
    test::require(ambientWithCaster.pixels == ambientWithoutCaster.pixels,
                  "shadowing changed ambient output instead of only the direct term");

    const auto slope = renderer.createMesh(makeSlopedReceiverGeometry());
    struct ReceiverAngle
    {
        const char* name;
        motor::MeshHandle mesh;
        motor::Mat4 model;
        motor::Vec3 lightPosition;
        float casterX;
        bool slope;
    };
    const ReceiverAngle cases[] = {
        {"flat low", receiver,
         motor::Mat4::scale({12.0f, 1.0f, 12.0f}), {10.0f, 3.0f, 0.0f},
         6.0f, false},
        {"flat high", receiver,
         motor::Mat4::scale({12.0f, 1.0f, 12.0f}), {3.0f, 10.0f, 0.0f},
         3.5f, false},
        {"slope low", slope, motor::Mat4::identity(), {10.0f, 3.0f, 0.0f},
         6.0f, true},
        {"slope high", slope, motor::Mat4::identity(), {3.0f, 10.0f, 0.0f},
         3.5f, true}};
    for (const auto& scenario : cases)
    {
        auto angleLit = lit;
        angleLit.lightDirection = scenario.lightPosition.norm();
        auto angleShadowed = angleLit;
        angleShadowed.shadowsEnabled = true;
        const float groundY = scenario.slope ? -0.35f * scenario.casterX : 0.0f;
        const auto scenarioCaster = motor::Mat4::translation(
            {scenario.casterX, groundY + 1.25f, 0.0f}) *
            motor::Mat4::scale({1.0f, 2.5f, 1.0f});
        const auto unshadowedView = renderShadowReceiver(
            engine, renderer, scenario.mesh, box, scenarioCaster, true,
            angleLit, scenario.lightPosition, scenario.model);
        const auto selfShadowView = renderShadowReceiver(
            engine, renderer, scenario.mesh, box, scenarioCaster, false,
            angleShadowed, scenario.lightPosition, scenario.model);
        const auto acnePixels = countDifferentPixels(
            unshadowedView, selfShadowView, 0, 0,
            unshadowedView.width, unshadowedView.height);
        if (acnePixels != 0)
            throw std::runtime_error(std::string(scenario.name) +
                " receiver self-shadowed in a fixed close view (" +
                std::to_string(acnePixels) + " pixels)");
        const auto shadowedView = renderShadowReceiver(
            engine, renderer, scenario.mesh, box, scenarioCaster, true,
            angleShadowed, scenario.lightPosition, scenario.model);
        const auto shadowPixels = countDifferentPixels(
            unshadowedView, shadowedView, 0, 0,
            unshadowedView.width, unshadowedView.height);
        if (shadowPixels < 80)
            throw std::runtime_error(std::string(scenario.name) +
                " fixed view lost its cast shadow");
        test::require(countPartialShadowPixels(unshadowedView, shadowedView) > 4,
                      "shadow filtering lost the soft boundary on a fixed receiver view");
        test::require(countDeepShadowPixels(unshadowedView, shadowedView) > 20,
                      "shadow filtering blurred the whole fixed-view shadow");
    }

    GLuint sentinelTexture = 0;
    glGenTextures(1, &sentinelTexture);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, sentinelTexture);
    glActiveTexture(GL_TEXTURE3);
    (void)renderShadowReceiver(engine, renderer, receiver, box,
                               boxModel(6.0f), true, receivingMaterial);
    GLint restoredActiveTexture = 0;
    glGetIntegerv(GL_ACTIVE_TEXTURE, &restoredActiveTexture);
    glActiveTexture(GL_TEXTURE0);
    GLint restoredTexture = 0;
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &restoredTexture);
    glActiveTexture(GL_TEXTURE3);
    glBindTexture(GL_TEXTURE_2D, 0);
    glDeleteTextures(1, &sentinelTexture);
    test::require(restoredActiveTexture == GL_TEXTURE3 &&
                      restoredTexture == static_cast<GLint>(sentinelTexture),
                  "shadow sampling did not restore the caller texture state");

    renderer.releaseMesh(slope);
    renderer.releaseMesh(ridge);
}

void testShadowCoverageFade(motor::Engine& engine,
                            motor::Renderer3D& renderer)
{
    const motor::DirectionalShadowCoverage3D coverage;
    test::require(coverage.mapResolution() == 4096 &&
                      std::abs(coverage.worldExtent() - 300.0f) < 0.001f,
                  "viewer shadow coverage must use one 4096 map over 300 metres");
    const auto plane = renderer.createPlane();
    const auto box = renderer.createBox();
    const auto shadowEffect = [&](float viewerX) {
        const auto baseline = renderCoverageShadow(
            engine, renderer, plane, box, viewerX, false);
        const auto shadowed = renderCoverageShadow(
            engine, renderer, plane, box, viewerX, true);
        return totalShadowDimming(baseline, shadowed);
    };
    const auto inner = shadowEffect(0.0f);
    const auto nearEdge = shadowEffect(140.0f);
    const auto atEdge = shadowEffect(150.0f);
    const auto outside = shadowEffect(160.0f);
    if (inner <= 2000)
        throw std::runtime_error(
            "viewer-centered coverage lost an interior box shadow");
    if (!(nearEdge > 0 && nearEdge < inner * 0.7))
        throw std::runtime_error(
            "shadow did not fade smoothly while crossing the coverage edge");
    test::require(atEdge < nearEdge && outside == 0,
                  "shadow coverage did not fade fully beyond the map boundary");

    struct FlightPose
    {
        const char* name;
        float z;
        float y;
        bool compareWithPrevious;
    };
    const FlightPose flight[] = {
        {"start", 0.0f, 5.0f, false},
        {"coverage quarter", 37.5f, 5.0f, true},
        {"coverage midpoint", 112.5f, 5.0f, true},
        {"coverage edge", 149.0f, 5.0f, true},
        {"high flight", 186.5f, 25.0f, false},
        {"altitude reset", 224.0f, 5.0f, false}};
    // Altitude changes alter camera scale, so those poses assert preserved
    // receiver dimming while same-altitude movement gets frame continuity checks.
    Image previousFrame{};
    std::uint64_t previousDimming = 0;
    for (const auto& pose : flight)
    {
        const auto baseline = renderCoverageFlightPose(
            engine, renderer, plane, box, pose.z, pose.y, false);
        const auto shadowed = renderCoverageFlightPose(
            engine, renderer, plane, box, pose.z, pose.y, true);
        const auto dimming = totalShadowDimming(baseline, shadowed);
        if (dimming < 2000)
            throw std::runtime_error(std::string("flight pose ") + pose.name +
                " lost the off-screen caster's visible receiver shadow");

        if (pose.compareWithPrevious)
        {
            const auto changed = countDifferentPixels(
                previousFrame, shadowed, 0, 0, shadowed.width, shadowed.height);
            const auto framePixels = static_cast<std::size_t>(
                shadowed.width) * static_cast<std::size_t>(shadowed.height);
            const auto dimmingDelta = dimming > previousDimming
                ? dimming - previousDimming : previousDimming - dimming;
            if (changed > framePixels / 20 || dimmingDelta > previousDimming / 4)
                throw std::runtime_error(std::string("flight pose ") + pose.name +
                    " introduced a shadow jump while coverage followed the viewer (" +
                    std::to_string(changed) + " pixels changed, dimming " +
                    std::to_string(dimming) + " after " +
                    std::to_string(previousDimming) + ")");
        }
        previousFrame = shadowed;
        previousDimming = dimming;
    }
}

void testShadowDepthPreview(motor::Engine& engine, motor::Renderer3D& renderer)
{
    const auto size = renderer.shadowDepthTargetSize();
    test::require(size.first == 4096 && size.second == 4096,
                  "directional shadow depth target must start at 4096 by 4096");

    const auto plane = renderer.createPlane();
    const auto box = renderer.createBox();
    motor::Camera3D light;
    light.setPosition({5.0f, 7.0f, 6.0f});
    light.lookAt({0.0f, 0.0f, 0.0f});
    const auto lightViewProjection =
        directionalProjection(8.0f, 0.1f, 30.0f) * light.viewMatrix();
    const auto first = drawShadowPreview(
        engine, renderer, lightViewProjection, plane, box);

    GLint framebufferBefore = 0;
    GLint viewportBefore[4]{};
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &framebufferBefore);
    glGetIntegerv(GL_VIEWPORT, viewportBefore);
    glViewport(9, 7, 43, 37);
    GLint customViewport[4]{};
    glGetIntegerv(GL_VIEWPORT, customViewport);
    renderer.beginShadowDepthPass(
        light.projectionMatrix(1.0f) * light.viewMatrix());
    renderer.drawShadowDepth(plane,
                             motor::Mat4::scale({6.0f, 1.0f, 6.0f}));
    renderer.drawShadowDepth(
        box, motor::Mat4::translation({0.0f, 1.0f, 0.0f}));
    renderer.endShadowDepthPass();
    GLint framebufferAfter = 0;
    GLint viewportAfter[4]{};
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &framebufferAfter);
    glGetIntegerv(GL_VIEWPORT, viewportAfter);
    test::require(framebufferAfter == framebufferBefore,
                  "shadow depth pass did not restore the framebuffer");
    test::require(std::equal(std::begin(customViewport), std::end(customViewport),
                             std::begin(viewportAfter)),
                  "shadow depth pass did not restore the viewport");

    int minimum = 255;
    int maximum = 0;
    for (int row = 8; row < 104; ++row)
        for (int column = 8; column < 104; ++column)
        {
            const auto offset = static_cast<std::size_t>(
                (row * first.width + column) * 4);
            minimum = std::min(minimum, static_cast<int>(first.pixels[offset]));
            maximum = std::max(maximum, static_cast<int>(first.pixels[offset]));
        }
    test::require(maximum - minimum > 20,
                  "depth preview did not show separation between receiver and raised caster");

    const auto sampledDepth = [&](motor::Vec3 worldPosition) {
        const auto clip = lightViewProjection.transformPoint(worldPosition);
        const int column = 8 + static_cast<int>((clip.x * 0.5f + 0.5f) * 96.0f);
        const int row = 8 + static_cast<int>((clip.y * 0.5f + 0.5f) * 96.0f);
        if (column < 8 || column >= 104 || row < 8 || row >= 104)
            return -1;
        const auto offset = static_cast<std::size_t>(
            (row * first.width + column) * 4);
        return static_cast<int>(first.pixels[offset]);
    };
    const int casterDepth = sampledDepth({0.0f, 1.5f, 0.0f});
    int receiverDepthDifference = 0;
    for (const auto receiver : {motor::Vec3{3.0f, 0.0f, 3.0f},
                                motor::Vec3{-3.0f, 0.0f, 3.0f},
                                motor::Vec3{3.0f, 0.0f, -3.0f},
                                motor::Vec3{-3.0f, 0.0f, -3.0f}})
    {
        const int depth = sampledDepth(receiver);
        if (depth >= 0)
            receiverDepthDifference = std::max(
                receiverDepthDifference, std::abs(depth - casterDepth));
    }
    test::require(casterDepth >= 0 && receiverDepthDifference > 5,
                  "preview did not distinguish raised caster depth from a receiver patch");

    motor::Camera3D changedLight;
    changedLight.setPosition({-6.0f, 5.0f, 3.0f});
    changedLight.lookAt({0.0f, 0.0f, 0.0f});
    const auto changedLightViewProjection =
        directionalProjection(8.0f, 0.1f, 30.0f) * changedLight.viewMatrix();
    const auto changed = drawShadowPreview(
        engine, renderer, changedLightViewProjection, plane, box);
    test::require(countDifferentPixels(first, changed, 8, 8, 96, 96) > 50,
                  "changing the directional light did not change the depth preview");

    engine.beginFrame({17, 29, 43, 255});
    renderer.beginPass();
    bool rejectedOutOfBoundsPreview = false;
    try
    {
        renderer.drawShadowDepthPreview(300, 150, 32, 32);
    }
    catch (const std::out_of_range&)
    {
        rejectedOutOfBoundsPreview = true;
    }
    renderer.endPass();
    engine.endFrame();
    test::require(rejectedOutOfBoundsPreview,
                  "shadow depth preview accepted a rectangle outside the viewport");

    glViewport(customViewport[0], customViewport[1], customViewport[2],
               customViewport[3]);
    renderer.beginPass();
    renderer.draw(box, motor::Mat4::translation({0.0f, 0.0f, -3.0f}));
    renderer.endPass();
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &framebufferAfter);
    glGetIntegerv(GL_VIEWPORT, viewportAfter);
    test::require(framebufferAfter == framebufferBefore,
                  "normal drawing after the depth pass changed the framebuffer");
    test::require(std::equal(std::begin(customViewport), std::end(customViewport),
                             std::begin(viewportAfter)),
                  "normal drawing after the depth pass did not restore the viewport");
    glViewport(0, 0, drawableSize().first, drawableSize().second);
}

struct OverlappingBoxOptions
{
    bool nearFirst = false;
    bool overlayBefore3D = false;
    bool overlayAfter3D = false;
    bool separatePasses = false;
};

Image drawOverlappingBoxes(motor::Engine& engine, motor::Renderer3D& renderer,
                           motor::MeshHandle box, const motor::Camera3D& camera,
                           OverlappingBoxOptions options = {})
{
    renderer.setCamera(camera);
    engine.beginFrame({17, 29, 43, 255});
    if (options.overlayBefore3D)
        engine.renderer().fillRect({68, 48, 24, 24}, {240, 40, 210, 255});
    motor::CTransform3D nearBox;
    nearBox.position = {0.0f, 0.0f, -2.0f};
    nearBox.scale = {0.8f, 0.8f, 0.8f};
    nearBox.rotation = motor::Quaternion::fromAxisAngleDegrees(
        {0.0f, 1.0f, 0.0f}, 180.0f);
    motor::CTransform3D farBox;
    farBox.position = {0.0f, 0.0f, -4.0f};
    farBox.scale = {2.0f, 2.0f, 2.0f};
    if (options.separatePasses)
    {
        renderer.beginPass();
        renderer.draw(box, nearBox);
        renderer.endPass();
        renderer.beginPass();
        renderer.draw(box, farBox);
        renderer.endPass();
    }
    else
    {
        renderer.beginPass();
        if (options.nearFirst)
        {
            renderer.draw(box, nearBox);
            renderer.draw(box, farBox);
        }
        else
        {
            renderer.draw(box, farBox);
            renderer.draw(box, nearBox);
        }
        renderer.endPass();
    }
    if (options.overlayAfter3D)
        engine.renderer().fillRect({68, 48, 24, 24}, {240, 40, 210, 255});
    if (options.overlayBefore3D || options.overlayAfter3D)
    {
        // Flush only after 3D so a missed transition would cover the near box.
        engine.renderer().fillWorldRect({0.0f, 0.0f, 0.01f, 0.01f},
                                        {0, 0, 0, 0});
    }
    const auto [width, height] = drawableSize();
    auto image = readPixels(width, height, GL_BACK);
    engine.endFrame();
    return image;
}

struct Rgb { unsigned char r, g, b; };

bool matches(const unsigned char* pixel, Rgb color)
{
    return std::abs(static_cast<int>(pixel[0]) - color.r) <= 2 &&
           std::abs(static_cast<int>(pixel[1]) - color.g) <= 2 &&
           std::abs(static_cast<int>(pixel[2]) - color.b) <= 2;
}

std::size_t countColor(const Image& image, Rgb color)
{
    std::size_t count = 0;
    for (std::size_t i = 0; i + 3 < image.pixels.size(); i += 4)
    {
        if (matches(image.pixels.data() + i, color))
            ++count;
    }
    return count;
}

struct Bounds { int left, top, right, bottom; };

Bounds colorBounds(const Image& image, Rgb color)
{
    Bounds bounds{image.width, image.height, -1, -1};
    for (int y = 0; y < image.height; ++y)
        for (int x = 0; x < image.width; ++x)
        {
            const auto i = static_cast<std::size_t>((y * image.width + x) * 4);
            if (matches(image.pixels.data() + i, color))
            {
                bounds.left = std::min(bounds.left, x);
                bounds.top = std::min(bounds.top, y);
                bounds.right = std::max(bounds.right, x);
                bounds.bottom = std::max(bounds.bottom, y);
            }
        }
    return bounds;
}

Bounds colorBounds(const Image& image, Rgb color, int left, int right)
{
    Bounds bounds{right, image.height, -1, -1};
    for (int y = 0; y < image.height; ++y)
        for (int x = left; x < right; ++x)
        {
            const auto i = static_cast<std::size_t>((y * image.width + x) * 4);
            if (matches(image.pixels.data() + i, color))
            {
                bounds.left = std::min(bounds.left, x);
                bounds.top = std::min(bounds.top, y);
                bounds.right = std::max(bounds.right, x);
                bounds.bottom = std::max(bounds.bottom, y);
            }
        }
    return bounds;
}
} // namespace

int main()
{
    motor::EngineConfig config;
    config.title = "motor 3D pass smoke test";
    config.width = 160;
    config.height = 120;
    config.driver = motor::RenderDriver::OpenGL;
    config.framerate = 0;
    motor::Engine engine(config);
    auto& pass = engine.renderer3D();

    constexpr const char* validVertex = R"(
        #version 330 core
        layout(location = 0) in vec3 aPosition;
        void main() { gl_Position = vec4(aPosition, 1.0); }
    )";
    constexpr const char* validFragment = R"(
        #version 330 core
        out vec4 fragColor;
        void main() { fragColor = vec4(1.0); }
    )";
    const auto customShader = pass.createShader(validVertex, validFragment);
    constexpr const char* selectableVertex = R"(
        #version 330 core
        layout(location = 0) in vec3 aPosition;
        layout(location = 1) in vec4 aColor;
        uniform mat4 uView;
        uniform mat4 uProjection;
        uniform mat4 uModel;
        void main() { gl_Position = uProjection * uView * uModel * vec4(aPosition, 1.0); }
    )";
    constexpr const char* selectableFragment = R"(
        #version 330 core
        uniform float uIntensity;
        out vec4 fragColor;
        void main() { fragColor = vec4(uIntensity, 0.0, 1.0, 1.0); }
    )";
    const auto selectableShader = pass.createShader(selectableVertex, selectableFragment);
    const auto selectableMesh = pass.createMesh(motor::Geometry3D{
        {{{-0.35f, -0.35f, -3.0f}, {12, 210, 80, 255}},
         {{0.35f, -0.35f, -3.0f}, {12, 210, 80, 255}},
         {{0.0f, 0.35f, -3.0f}, {12, 210, 80, 255}}}, {0, 1, 2}});
    engine.beginFrame({17, 29, 43, 255});
    pass.beginPass();
    pass.draw(selectableMesh, motor::Mat4::translation({-1.0f, 0.0f, 0.0f}));
    motor::ShaderParameters shaderParameters;
    shaderParameters.set("uIntensity", 1.0f);
    pass.draw(selectableMesh, motor::Mat4::identity(), selectableShader,
              shaderParameters);
    pass.draw(selectableMesh, motor::Mat4::translation({1.0f, 0.0f, 0.0f}));
    pass.endPass();
    const auto [selectableWidth, selectableHeight] = drawableSize();
    const auto selectableImage = readPixels(selectableWidth, selectableHeight, GL_BACK);
    engine.endFrame();
    test::require(countColor(selectableImage, {255, 0, 255}) > 20,
                  "custom ShaderHandle draw did not use the selected shader");
    test::require(countColor(selectableImage, {12, 210, 80}) > 20,
                  "default drawing after a custom shader did not restore the built-in pipeline");
    pass.releaseMesh(selectableMesh);
    pass.releaseShader(selectableShader);

    constexpr const char* backgroundVertex = R"(
        #version 330 core
        layout(location = 0) in vec3 aPosition;
        void main() { gl_Position = vec4(aPosition.xy, 1.0, 1.0); }
    )";
    constexpr const char* backgroundFragment = R"(
        #version 330 core
        uniform vec3 uColor;
        out vec4 fragColor;
        void main() { fragColor = vec4(uColor, 1.0); }
    )";
    const auto backgroundShader = pass.createShader(backgroundVertex, backgroundFragment);
    const auto backgroundMesh = pass.createMesh(motor::Geometry3D{
        {{{-1.0f, -1.0f, 0.0f}, {255, 255, 255, 255}},
         {{3.0f, -1.0f, 0.0f}, {255, 255, 255, 255}},
         {{-1.0f, 3.0f, 0.0f}, {255, 255, 255, 255}}}, {0, 1, 2}});
    engine.beginFrame({17, 29, 43, 255});
    pass.beginPass();
    glDepthFunc(GL_LESS);
    glDepthMask(GL_TRUE);
    motor::ShaderParameters backgroundParameters;
    backgroundParameters.set("uColor", motor::Vec3{0.1f, 0.7f, 0.9f});
    pass.drawBackground(backgroundMesh, motor::Mat4::identity(), backgroundShader,
                        backgroundParameters);
    GLint backgroundDepthFunction = 0;
    GLboolean backgroundDepthWrite = GL_FALSE;
    glGetIntegerv(GL_DEPTH_FUNC, &backgroundDepthFunction);
    glGetBooleanv(GL_DEPTH_WRITEMASK, &backgroundDepthWrite);
    test::require(glIsEnabled(GL_DEPTH_TEST) == GL_TRUE &&
                      backgroundDepthFunction == GL_LESS &&
                      backgroundDepthWrite == GL_TRUE,
                  "background draw did not preserve active depth testing and prior depth state");
    const auto [backgroundWidth, backgroundHeight] = drawableSize();
    const auto backgroundImage = readPixels(backgroundWidth, backgroundHeight, GL_BACK);
    pass.endPass();
    engine.endFrame();
    test::require(countColor(backgroundImage, {26, 179, 230}) >
                      static_cast<std::size_t>(backgroundWidth * backgroundHeight / 2),
                  "far-depth background shader with typed uniforms did not cover the cleared scene");
    constexpr const char* terrainVertex = R"(
        #version 330 core
        layout(location = 0) in vec3 aPosition;
        void main() { gl_Position = vec4(aPosition.xy, 0.5, 1.0); }
    )";
    const auto terrainShader = pass.createShader(terrainVertex, backgroundFragment);
    motor::ShaderParameters terrainParameters;
    terrainParameters.set("uColor", motor::Vec3{0.2f, 0.9f, 0.3f});
    engine.beginFrame({17, 29, 43, 255});
    pass.beginPass();
    pass.drawBackground(backgroundMesh, motor::Mat4::identity(), backgroundShader,
                        backgroundParameters);
    pass.draw(backgroundMesh, motor::Mat4::identity(), terrainShader,
              terrainParameters);
    const auto farTerrainImage = readPixels(backgroundWidth, backgroundHeight, GL_BACK);
    pass.endPass();
    engine.endFrame();
    test::require(countColor(farTerrainImage, {51, 230, 77}) >
                      static_cast<std::size_t>(backgroundWidth * backgroundHeight / 2),
                  "far-depth terrain draw was blocked by background depth writes");
    pass.releaseMesh(backgroundMesh);
    pass.releaseShader(terrainShader);
    pass.releaseShader(backgroundShader);
    bool releasedShaderRejected = false;
    engine.beginFrame({17, 29, 43, 255});
    pass.beginPass();
    try { pass.draw(pass.createBox(), motor::Mat4::identity(), selectableShader); }
    catch (const std::invalid_argument&) { releasedShaderRejected = true; }
    pass.endPass();
    engine.endFrame();
    test::require(releasedShaderRejected,
                  "released ShaderHandle remained selectable for a draw");
    pass.releaseShader(customShader);
    bool vertexDiagnostic = false;
    try { (void)pass.createShader("#version 330 core\nvoid main() { broken }", validFragment); }
    catch (const std::runtime_error& error) {
        vertexDiagnostic = std::string(error.what()).find("vertex shader compile failed") !=
                           std::string::npos;
    }
    test::require(vertexDiagnostic, "invalid vertex shader did not identify its stage");
    bool fragmentDiagnostic = false;
    try { (void)pass.createShader(validVertex, "#version 330 core\nvoid main() { broken }"); }
    catch (const std::runtime_error& error) {
        fragmentDiagnostic = std::string(error.what()).find("fragment shader compile failed") !=
                             std::string::npos;
    }
    test::require(fragmentDiagnostic, "invalid fragment shader did not identify its stage");
    constexpr const char* mismatchedVertex = R"(
        #version 330 core
        out vec3 vValue;
        void main() { vValue = vec3(1.0); gl_Position = vec4(0.0); }
    )";
    constexpr const char* mismatchedFragment = R"(
        #version 330 core
        in vec4 vValue;
        out vec4 fragColor;
        void main() { fragColor = vValue; }
    )";
    bool linkDiagnostic = false;
    try { (void)pass.createShader(mismatchedVertex, mismatchedFragment); }
    catch (const std::runtime_error& error) {
        linkDiagnostic = std::string(error.what()).find("program link failed") !=
                         std::string::npos;
    }
    test::require(linkDiagnostic, "incompatible shader pair did not identify link failure");

    engine.beginFrame({17, 29, 43, 255});
    engine.renderer().fillRect({0, 0, 4, 4}, {255, 0, 0, 255});
    pass.beginPass();
    const auto box = pass.createBox();
    const auto plane = pass.createPlane();
    pass.draw(box, motor::Mat4::identity());
    pass.draw(box, motor::Mat4::identity());
    pass.endPass();
    pass.beginPass();
    pass.draw(plane, motor::Mat4::identity());
    bool rejectedMesh = false;
    try { pass.draw(motor::MeshHandle{9999}, motor::Mat4::identity()); }
    catch (const std::invalid_argument&) { rejectedMesh = true; }
    pass.endPass();
    const auto stats = pass.stats();
    test::require(rejectedMesh, "unknown mesh draw must be rejected");
    test::require(stats.drawCalls == 3 && stats.submittedIndices == 78 &&
                      stats.triangles == 26,
                  "3D statistics must accumulate successful box and plane draws across passes, excluding 2D and rejected draws");
    engine.endFrame();

    engine.beginFrame({17, 29, 43, 255});
    test::require(pass.stats().drawCalls == 0 && pass.stats().submittedIndices == 0 &&
                      pass.stats().triangles == 0,
                  "3D statistics must reset at the next frame boundary");
    engine.endFrame();
    const auto expectInvalidMesh = [&pass](const motor::Geometry3D& geometry,
                                           const char* expected) {
        bool rejectedGeometry = false;
        try { (void)pass.createMesh(geometry); }
        catch (const std::invalid_argument& error) {
            rejectedGeometry = std::string(error.what()).find(expected) != std::string::npos;
        }
        test::require(rejectedGeometry, "invalid mesh was not rejected descriptively");
    };
    expectInvalidMesh({}, "at least one vertex");
    motor::Geometry3D noIndices;
    noIndices.vertices.push_back({{0.0f, 0.0f, 0.0f}, {255, 255, 255, 255}});
    expectInvalidMesh(noIndices, "at least one index");
    motor::Geometry3D malformed;
    malformed.vertices.push_back({{0.0f, 0.0f, 0.0f}, {255, 255, 255, 255}});
    malformed.indices = {0, 0};
    expectInvalidMesh(malformed, "complete triangles");
    malformed.indices = {0, 1, 0};
    expectInvalidMesh(malformed, "missing vertex");
    malformed.vertices[0].position.x = std::numeric_limits<float>::infinity();
    malformed.indices = {0, 0, 0};
    expectInvalidMesh(malformed, "non-finite");
    bool protectedPrimitiveRejected = false;
    try { pass.releaseMesh(pass.createBox()); }
    catch (const std::invalid_argument&) { protectedPrimitiveRejected = true; }
    bool protectedPlaneRejected = false;
    try { pass.releaseMesh(pass.createPlane()); }
    catch (const std::invalid_argument&) { protectedPlaneRejected = true; }
    test::require(protectedPrimitiveRejected && protectedPlaneRejected,
                  "cached box or plane was released");
    bool passCreationRejected = false;
    pass.beginPass();
    test::require(pass.createBox().value == box.value,
                  "cached built-in meshes must remain available inside a 3D pass");
    try { (void)pass.createMesh(motor::Geometry3D{{{{0.0f, 0.0f, 0.0f}, {255, 255, 255, 255}}}, {0, 0, 0}}); }
    catch (const std::logic_error&) { passCreationRejected = true; }
    pass.endPass();
    test::require(passCreationRejected, "custom mesh creation inside a 3D pass was accepted");
    const auto releaseProbe = pass.createMesh(motor::Geometry3D{
        {{{0.0f, 0.0f, -3.0f}, {255, 255, 255, 255}},
         {{0.5f, 0.0f, -3.0f}, {255, 255, 255, 255}},
         {{0.0f, 0.5f, -3.0f}, {255, 255, 255, 255}}}, {0, 1, 2}});
    bool passReleaseRejected = false;
    pass.beginPass();
    try { pass.releaseMesh(releaseProbe); }
    catch (const std::logic_error& error) {
        passReleaseRejected = std::string(error.what()).find("outside a 3D pass") !=
                              std::string::npos;
    }
    pass.endPass();
    test::require(passReleaseRejected, "custom mesh release inside a 3D pass was not descriptively rejected");
    bool wrongThreadRejected = false;
    std::thread worker([&] {
        try { (void)pass.createMesh(motor::Geometry3D{{{{0.0f, 0.0f, 0.0f}, {255, 255, 255, 255}}}, {0, 0, 0}}); }
        catch (const std::logic_error&) { wrongThreadRejected = true; }
    });
    worker.join();
    test::require(wrongThreadRejected, "custom mesh creation on another thread was accepted");
    bool releaseWrongThreadRejected = false;
    std::thread releaseWorker([&] {
        try { pass.releaseMesh(releaseProbe); }
        catch (const std::logic_error& error) {
            releaseWrongThreadRejected = std::string(error.what()).find("renderer thread") !=
                                         std::string::npos;
        }
    });
    releaseWorker.join();
    test::require(releaseWrongThreadRejected,
                  "custom mesh release on another thread was not descriptively rejected");
    pass.releaseMesh(releaseProbe);
    const auto expectInvalidRelease = [&pass](motor::MeshHandle handle, const char* expected) {
        bool rejected = false;
        try { pass.releaseMesh(handle); }
        catch (const std::invalid_argument& error) {
            rejected = std::string(error.what()).find(expected) != std::string::npos;
        }
        test::require(rejected, "invalid mesh release was not descriptively rejected");
    };
    expectInvalidRelease(releaseProbe, "live mesh");
    expectInvalidRelease(motor::MeshHandle{0xfedcba98u}, "live mesh");
    expectInvalidRelease(motor::MeshHandle{0}, "live mesh");
    motor::Geometry3D custom;
    custom.vertices.resize(65537, {{100.0f, 100.0f, 100.0f}, {12, 210, 80, 255}});
    custom.vertices[65534] = {{-0.8f, -0.8f, -3.0f}, {12, 210, 80, 255}};
    custom.vertices[65535] = {{0.8f, -0.8f, -3.0f}, {12, 210, 80, 255}};
    custom.vertices[65536] = {{0.0f, 0.8f, -3.0f}, {12, 210, 80, 255}};
    custom.indices = {65534, 65535, 65536};
    const auto customMesh = pass.createMesh(custom);
    custom.vertices.clear();
    custom.indices.clear();
    pass.setCamera(motor::Camera3D{});
    engine.beginFrame({17, 29, 43, 255});
    pass.beginPass();
    pass.draw(customMesh, motor::Mat4::identity());
    pass.endPass();
    const auto [customWidth, customHeight] = drawableSize();
    const auto customImage = readPixels(customWidth, customHeight, GL_BACK);
    engine.endFrame();
    test::require(countColor(customImage, {12, 210, 80}) > 100,
                  "custom mesh did not draw after CPU arrays were discarded with 32-bit indices");
    const auto sharedCustomMesh = pass.createMesh(motor::Geometry3D{
        {{{-0.5f, -0.5f, -3.0f}, {210, 40, 100, 255}},
         {{0.5f, -0.5f, -3.0f}, {210, 40, 100, 255}},
         {{0.0f, 0.5f, -3.0f}, {210, 40, 100, 255}}}, {0, 1, 2}});
    engine.beginFrame({17, 29, 43, 255});
    pass.beginPass();
    pass.draw(sharedCustomMesh, motor::Mat4::translation({-0.5f, 0.0f, 0.0f}));
    pass.draw(sharedCustomMesh, motor::Mat4::translation({0.5f, 0.0f, 0.0f}));
    pass.endPass();
    engine.endFrame();
    pass.releaseMesh(sharedCustomMesh);
    const auto materialMesh = pass.createMesh(motor::Geometry3D{
        {{{-0.4f, -0.4f, -3.0f}, {255, 255, 255, 255}},
         {{0.4f, -0.4f, -3.0f}, {255, 255, 255, 255}},
         {{0.0f, 0.4f, -3.0f}, {255, 255, 255, 255}}}, {0, 1, 2}});
    const motor::Material3D litMaterial{
        .tint = {255, 255, 255, 255},
        .lightingEnabled = true,
        .ambient = 0.2f,
        .directional = 0.8f,
        .lightDirection = {0.0f, 0.0f, 1.0f}};
    engine.beginFrame({17, 29, 43, 255});
    pass.beginPass();
    pass.draw(materialMesh, motor::Mat4::translation({-0.65f, 0.0f, 0.0f}));
    pass.draw(materialMesh, motor::Mat4::translation({0.65f, 0.0f, 0.0f}),
              motor::Material3D{{30, 90, 230, 255}});
    pass.draw(materialMesh, motor::Mat4::translation({0.0f, -0.8f, 0.0f}));
    pass.endPass();
    const auto [materialWidth, materialHeight] = drawableSize();
    const auto materialImage = readPixels(materialWidth, materialHeight, GL_BACK);
    engine.endFrame();
    const auto defaultBounds = colorBounds(materialImage, {255, 255, 255});
    const auto tintedBounds = colorBounds(materialImage, {30, 90, 230});
    test::require(countColor(materialImage, {255, 255, 255}) > 100,
                  "default material did not preserve white mesh vertex colours");
    test::require(countColor(materialImage, {30, 90, 230}) > 100,
                  "per-draw material did not apply game-supplied tint to a shared mesh");
    test::require(defaultBounds.left < materialImage.width / 2 &&
                      defaultBounds.right > materialImage.width / 2 &&
                      tintedBounds.left > materialImage.width / 2,
                  "per-draw transforms or default material restoration moved the wrong mesh instance");
    pass.releaseMesh(materialMesh);
    const motor::Color lightingVertexColor{200, 100, 50, 255};
    const motor::Geometry3D coplanarFaces{
        {{{-0.7f, -0.5f, 0.0f}, lightingVertexColor},
         {{0.7f, -0.5f, 0.0f}, lightingVertexColor},
         {{0.7f, 0.5f, 0.0f}, lightingVertexColor},
         {{-0.7f, 0.5f, 0.0f}, lightingVertexColor}},
        {0, 1, 2, 0, 2, 3}};
    const auto coplanarMesh = pass.createMesh(coplanarFaces);
    const motor::Mat4 placedTriangle = motor::Mat4::translation({0.0f, 0.0f, -3.0f});
    const auto unlitFaces = drawMaterial(engine, pass, coplanarMesh,
                                         motor::Material3D{}, placedTriangle);
    test::require(countColor(unlitFaces, {200, 100, 50}) > 100,
                  "default material changed vertex colour without opting into lighting");
    const auto litCoplanarFaces = drawMaterial(engine, pass, coplanarMesh,
                                               litMaterial, placedTriangle);
    test::require(countColor(litCoplanarFaces, {200, 100, 50}) > 100,
                  "coplanar indexed faces did not receive stable full directional light");
    const auto faceBounds = colorBounds(unlitFaces, {200, 100, 50});
    test::require(faceBounds.right > faceBounds.left &&
                      faceBounds.bottom > faceBounds.top,
                  "unlit coplanar face did not provide a framebuffer sample region");
    test::require(countDifferentPixels(unlitFaces, litCoplanarFaces,
                                       faceBounds.left, faceBounds.top,
                                       faceBounds.right - faceBounds.left + 1,
                                       faceBounds.bottom - faceBounds.top + 1) == 0,
                  "adjacent coplanar indexed triangles had a visible lighting seam");
    engine.window().setWindowSize(240, 160);
    test::require(SDL_SyncWindow(SDL_GL_GetCurrentWindow()),
                  "SDL could not synchronize the second coplanar face resize");
    const auto resizedCoplanarFaces = drawMaterial(
        engine, pass, coplanarMesh, litMaterial, placedTriangle);
    const auto resizedUnlitFaces = drawMaterial(
        engine, pass, coplanarMesh, motor::Material3D{}, placedTriangle);
    const auto resizedFaceBounds = colorBounds(resizedUnlitFaces, {200, 100, 50});
    test::require(resizedFaceBounds.right > resizedFaceBounds.left &&
                      resizedFaceBounds.bottom > resizedFaceBounds.top &&
                      countDifferentPixels(resizedUnlitFaces, resizedCoplanarFaces,
                                           resizedFaceBounds.left, resizedFaceBounds.top,
                                           resizedFaceBounds.right - resizedFaceBounds.left + 1,
                                           resizedFaceBounds.bottom - resizedFaceBounds.top + 1) == 0,
                  "coplanar indexed faces developed a lighting seam at a second drawable size");
    engine.window().setWindowSize(160, 120);
    test::require(SDL_SyncWindow(SDL_GL_GetCurrentWindow()),
                  "SDL could not restore the renderer test's initial drawable size");
    auto reversedLight = litMaterial;
    reversedLight.lightDirection = {0.0f, 0.0f, -1.0f};
    const auto reversedFaces = drawMaterial(engine, pass, coplanarMesh,
                                            reversedLight, placedTriangle);
    test::require(countColor(reversedFaces, {40, 20, 10}) > 100,
                  "reversing directional light did not leave ambient-only colour");

    const motor::Geometry3D tiltedFace{
        {{{-0.7f, -0.5f, 0.0f}, lightingVertexColor},
         {{0.7f, -0.5f, 0.0f}, lightingVertexColor},
         {{0.0f, 0.5f, -0.75f}, lightingVertexColor}},
        {0, 1, 2}};
    const auto tiltedMesh = pass.createMesh(tiltedFace);
    const auto litTiltedFace = drawMaterial(engine, pass, tiltedMesh,
                                            litMaterial, placedTriangle);
    test::require(countColor(litTiltedFace, {168, 84, 42}) > 100,
                  "tilted face did not use its world-space flat normal for directional light");
    auto rotatedLight = litMaterial;
    rotatedLight.lightDirection = {0.70710678f, 0.0f, 0.70710678f};
    const auto rotatedFace = drawMaterial(
        engine, pass, coplanarMesh, rotatedLight,
        placedTriangle * motor::Mat4::rotation(
            motor::Quaternion::fromAxisAngleDegrees({0.0f, 1.0f, 0.0f}, 45.0f)));
    test::require(countColor(rotatedFace, {200, 100, 50}) > 100,
                  "rotated geometry did not light using its world-space normal");
    pass.releaseMesh(tiltedMesh);
    pass.releaseMesh(coplanarMesh);
    bool staleRejected = false;
    pass.beginPass();
    try { pass.draw(sharedCustomMesh, motor::Mat4::identity()); }
    catch (const std::invalid_argument&) { staleRejected = true; }
    pass.endPass();
    test::require(staleRejected, "released custom mesh remained drawable");
    const auto afterRelease = pass.createMesh(motor::Geometry3D{
        {{{-0.5f, -0.5f, -3.0f}, {210, 40, 100, 255}},
         {{0.5f, -0.5f, -3.0f}, {210, 40, 100, 255}},
         {{0.0f, 0.5f, -3.0f}, {210, 40, 100, 255}}}, {0, 1, 2}});
    test::require(afterRelease.value != sharedCustomMesh.value, "released mesh identifier was reused");
    pass.releaseMesh(afterRelease);
    engine.beginFrame({17, 29, 43, 255});
    pass.beginPass();
    pass.draw(customMesh, motor::Mat4::identity());
    pass.endPass();
    const auto [survivorWidth, survivorHeight] = drawableSize();
    const auto survivorImage = readPixels(survivorWidth, survivorHeight, GL_BACK);
    engine.endFrame();
    test::require(countColor(survivorImage, {12, 210, 80}) > 100,
                  "releasing one custom mesh affected an unrelated live mesh");
    std::vector<std::uint32_t> retiredIdentifiers;
    for (int i = 0; i < 128; ++i)
    {
        const auto temporary = pass.createMesh(motor::Geometry3D{
            {{{0.0f, 0.0f, -3.0f}, {30, 200, 220, 255}},
             {{0.5f, 0.0f, -3.0f}, {30, 200, 220, 255}},
             {{0.0f, 0.5f, -3.0f}, {30, 200, 220, 255}}}, {0, 1, 2}});
        test::require(std::find(retiredIdentifiers.begin(), retiredIdentifiers.end(),
                                temporary.value) == retiredIdentifiers.end(),
                      "repeated mesh creation reused a retired identifier");
        retiredIdentifiers.push_back(temporary.value);
        pass.releaseMesh(temporary);
    }
    motor::Camera3D camera;
    const auto twoBoxes = drawBoxes(engine, pass, box, camera);
    constexpr Rgb green{70, 180, 90};
    constexpr Rgb yellow{220, 180, 60};
    test::require(countColor(twoBoxes, green) > 40,
                  "direct 3D draw did not show the box's green face");
    test::require(countColor(twoBoxes, yellow) > 10,
                  "direct 3D draw did not show the box's yellow face");
    const auto initialLeft = colorBounds(twoBoxes, green, 0, twoBoxes.width / 2);
    const auto initialRight = colorBounds(twoBoxes, green, twoBoxes.width / 2,
                                          twoBoxes.width);
    test::require(initialLeft.right >= initialLeft.left &&
                      initialRight.right >= initialRight.left,
                  "two direct transforms did not render separate box instances");
    const int initialGreenCenterX = (initialLeft.left + initialLeft.right) / 2;
    const int initialGreenCenterY = (initialLeft.top + initialLeft.bottom) / 2;
    test::require(initialLeft.bottom - initialLeft.top > 5 &&
                      initialLeft.right - initialLeft.left > 5,
                  "direct 3D draw did not produce a measurable face");
    camera.setPosition({0.7f, 0.0f, 0.0f});
    const auto movedCamera = drawBoxes(engine, pass, box, camera);
    const auto movedBounds = colorBounds(movedCamera, green);
    test::require((movedBounds.left + movedBounds.right) / 2 != initialGreenCenterX ||
                      (movedBounds.top + movedBounds.bottom) / 2 != initialGreenCenterY,
                  "moving Camera3D did not shift the rendered box bounds");

    camera.setPosition({});
    const auto nearFirst = drawOverlappingBoxes(
        engine, pass, box, camera, {.nearFirst = true});
    const auto farFirst = drawOverlappingBoxes(engine, pass, box, camera);
    const auto overlaid = drawOverlappingBoxes(
        engine, pass, box, camera, {.overlayAfter3D = true});
    constexpr Rgb overlayColor{240, 40, 210};
    const auto center = static_cast<std::size_t>((nearFirst.height / 2 * nearFirst.width +
                                                  nearFirst.width / 2) * 4);
    test::require(matches(nearFirst.pixels.data() + center, {220, 70, 70}),
                  "near red surface did not hide the far green surface when drawn first");
    test::require(matches(farFirst.pixels.data() + center, {220, 70, 70}),
                  "near red surface did not hide the far green surface when drawn last");
    const auto overlayBefore3D = drawOverlappingBoxes(
        engine, pass, box, camera, {.overlayBefore3D = true});
    const auto twoPasses = drawOverlappingBoxes(
        engine, pass, box, camera, {.separatePasses = true});
    const auto overlayAfterTwoPasses = drawOverlappingBoxes(
        engine, pass, box, camera,
        {.overlayAfter3D = true, .separatePasses = true});
    const auto twoPassCenter = static_cast<std::size_t>(
        (overlayBefore3D.height / 2 * overlayBefore3D.width +
         overlayBefore3D.width / 2) * 4);
    test::require(matches(overlayBefore3D.pixels.data() + twoPassCenter,
                          {220, 70, 70}),
                  "2D draws queued before 3D were not drawn before the 3D pass");
    test::require(matches(twoPasses.pixels.data() + twoPassCenter,
                          {220, 70, 70}),
                  "a later 3D pass cleared depth and exposed the farther surface");
    test::require(matches(overlayAfterTwoPasses.pixels.data() + twoPassCenter,
                          overlayColor),
                  "2D draws queued after 3D were not composited over both passes");
    test::require(countColor(overlaid, overlayColor) > 100,
                  "2D overlay was not visible over the depth-tested world");
    test::require(matches(overlaid.pixels.data() + center, overlayColor),
                  "2D overlay did not cover the center of the near surface");
    camera.setPosition({0.8f, 0.0f, 0.0f});
    const auto cameraMovedAfterOverlap = drawOverlappingBoxes(
        engine, pass, box, camera);
    const auto movedCenter = static_cast<std::size_t>(
        (cameraMovedAfterOverlap.height / 2 * cameraMovedAfterOverlap.width +
         cameraMovedAfterOverlap.width / 2) * 4);
    test::require(matches(cameraMovedAfterOverlap.pixels.data() + movedCenter,
                          {70, 180, 90}),
                  "depth buffer was not cleared after moving Camera3D between frames");

    camera.setPosition({});
    engine.window().setWindowSize(320, 160);
    test::require(SDL_SyncWindow(SDL_GL_GetCurrentWindow()),
                  "SDL could not synchronize the resized drawable");
    const auto resized = drawBoxes(engine, pass, box, camera);
    test::require(resized.width != twoBoxes.width || resized.height != twoBoxes.height,
                  "window resize did not change the drawable pixel size");
    test::require(resized.pixels.size() == static_cast<std::size_t>(resized.width) *
                      static_cast<std::size_t>(resized.height) * 4,
                  "3D resize readback did not match the drawable proportions");
    const auto resizedGreen = colorBounds(resized, green, 0, resized.width / 2);
    const float initialAspect = static_cast<float>(twoBoxes.width) / twoBoxes.height;
    const float resizedAspect = static_cast<float>(resized.width) / resized.height;
    test::require(std::abs(initialAspect - resizedAspect) > 0.5f,
                  "resize did not change the drawable aspect ratio enough to test projection");
    const auto faceRatio = [](const Bounds& b) {
        return static_cast<float>(b.right - b.left + 1) /
               static_cast<float>(b.bottom - b.top + 1);
    };
    test::require(std::abs(faceRatio(resizedGreen) - 1.0f) < 0.12f,
                  "green front face was distorted from square after resize");

    glViewport(7, 9, 101, 77);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_GREATER);
    glDepthMask(GL_FALSE);
    glClearDepth(0.37);
    glEnable(GL_SCISSOR_TEST);
    GLint viewportBefore[4]{};
    glGetIntegerv(GL_VIEWPORT, viewportBefore);

    pass.beginPass();
    requireViewport(viewportBefore, "3D pass changed the drawable viewport while entering");
    requirePassState("3D pass while active",
                     {.depthTest = true, .depthFunction = GL_LESS,
                      .depthWrite = GL_TRUE, .clearDepth = 1.0,
                      .scissorTest = false, .cullFace = false, .blend = true});
    pass.endPass();

    requireViewport(viewportBefore, "3D pass did not restore the viewport");
    requirePassState("3D pass restored prior state",
                     {.depthTest = true, .depthFunction = GL_GREATER,
                      .depthWrite = GL_FALSE, .clearDepth = 0.37,
                      .scissorTest = true, .cullFace = false, .blend = true});

    glViewport(11, 13, 79, 61);
    glDisable(GL_DEPTH_TEST);
    glDepthFunc(GL_ALWAYS);
    glDepthMask(GL_FALSE);
    glClearDepth(0.61);
    glDisable(GL_SCISSOR_TEST);
    glEnable(GL_CULL_FACE);
    glDisable(GL_BLEND);
    glGetIntegerv(GL_VIEWPORT, viewportBefore);
    pass.beginPass();
    requireViewport(viewportBefore,
                    "3D pass changed the viewport while entering from disabled depth testing");
    requirePassState("3D pass active from disabled depth testing",
                     {.depthTest = true, .depthFunction = GL_LESS,
                      .depthWrite = GL_TRUE, .clearDepth = 1.0,
                      .scissorTest = false, .cullFace = false, .blend = false});
    pass.endPass();
    requireViewport(viewportBefore,
                    "3D pass did not restore the viewport after disabled depth testing");
    requirePassState("3D pass restored disabled depth-testing state",
                     {.depthTest = false, .depthFunction = GL_ALWAYS,
                      .depthWrite = GL_FALSE, .clearDepth = 0.61,
                      .scissorTest = false, .cullFace = true, .blend = false});

    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glDepthFunc(GL_LESS);
    glDepthMask(GL_TRUE);
    glClearDepth(1.0);
    const auto [drawableWidth, drawableHeight] = drawableSize();
    glViewport(0, 0, drawableWidth, drawableHeight);
    testShadowDepthPreview(engine, pass);
    testMaterialShadows(engine, pass);
    testShadowCoverageFade(engine, pass);
    const auto withoutPass = drawFrame(engine, false);
    const auto withPass = drawFrame(engine, true);
    test::require(withoutPass.pixels == withPass.pixels,
            "empty 3D pass changed rendered 2D pixels");

    motor::EngineConfig sdlConfig;
    sdlConfig.driver = motor::RenderDriver::SDLRenderer;
    sdlConfig.framerate = 0;
    motor::Engine sdlEngine(sdlConfig);
    bool rejected = false;
    try
    {
        (void)sdlEngine.renderer3D();
    }
    catch (const std::runtime_error& error)
    {
        rejected = std::string(error.what()).find("select the OpenGL driver") !=
                   std::string::npos;
    }
    test::require(rejected, "SDL renderer did not clearly reject 3D access");
}
