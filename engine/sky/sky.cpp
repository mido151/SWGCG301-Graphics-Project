#include "sky.hpp"

#include <glm/gtc/matrix_transform.hpp>

#include "../asset-loader.hpp"
#include "../shader/shader.hpp"
#include "../mesh/mesh.hpp"
#include "../mesh/mesh-utils.hpp"
#include "../texture/texture2d.hpp"
#include "../texture/sampler.hpp"

namespace our {

    SkyRenderer::SkyRenderer(const nlohmann::json& data) {
        const std::string context = "the \"sky\" section";
        texture = AssetLoader<Texture2D>::get(requireField(data, "texture", context).get<std::string>());
        if (data.contains("sampler")) sampler = AssetLoader<Sampler>::get(data["sampler"].get<std::string>());
        if (data.contains("tint")) {
            auto t = data["tint"];
            tint = {t.at(0).get<float>(), t.at(1).get<float>(), t.at(2).get<float>(), t.at(3).get<float>()};
        }

        shader = std::make_unique<ShaderProgram>();
        shader->attach(data.value("vs", "assets/shaders/sky.vert"), GL_VERTEX_SHADER);
        shader->attach(data.value("fs", "assets/shaders/sky.frag"), GL_FRAGMENT_SHADER);
        shader->link();

        sphereMesh.reset(mesh_utils::sphere(48, 24));
    }

    SkyRenderer::~SkyRenderer() = default;   // unique_ptrs free the shader and mesh

    void SkyRenderer::draw(const glm::mat4& view, const glm::mat4& projection, const glm::vec3& cameraPosition) const {
        // ---- task 52: sky pipeline state ----
        // (When Rahma's PipelineState exists, these lines can become one PipelineState with
        //  depthTesting {enabled, GL_LEQUAL}, depthMask false, faceCulling {enabled, GL_FRONT}.)
        glEnable(GL_DEPTH_TEST);
        glDepthFunc(GL_LEQUAL);
        glDepthMask(GL_FALSE);
        glEnable(GL_CULL_FACE);
        glCullFace(GL_FRONT);
        glFrontFace(GL_CCW);
        glDisable(GL_BLEND);

        // ---- task 50: follow the camera ----
        // Move the unit sphere to the camera. Its size does not matter because the depth trick
        // (task 51, in sky.vert) puts it at the far plane anyway.
        glm::mat4 model = glm::translate(glm::mat4(1.0f), cameraPosition);

        shader->use();
        shader->set("transform", projection * view * model);
        shader->set("tint", tint);

        glActiveTexture(GL_TEXTURE0);
        texture->bind();
        if (sampler) sampler->bind(0);
        shader->set("tex", 0);

        sphereMesh->draw();

        // Put back the default state so the next object is not affected.
        if (sampler) Sampler::unbind(0);
        glDepthMask(GL_TRUE);
        glDepthFunc(GL_LESS);
        glCullFace(GL_BACK);
    }
}