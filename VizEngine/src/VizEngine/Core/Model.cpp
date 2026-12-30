// VizEngine/src/VizEngine/Core/Model.cpp

#include "Model.h"
#include "VizEngine/Log.h"
#include "VizEngine/Core/Files.h"
#include "VizEngine/Core/Paths.h"

#define TINYGLTF_NO_INCLUDE_STB_IMAGE
#define TINYGLTF_NO_STB_IMAGE_WRITE
#define TINYGLTF_NO_INCLUDE_STB_IMAGE_WRITE
#include "tiny_gltf.h"
#include "stb_image.h"
#include "gtc/quaternion.hpp"
#include "gtc/type_ptr.hpp"

#include <cmath>
#include <cstdint>
#include <filesystem>
#include <type_traits>

namespace VizEngine
{
    //==========================================================================
    // File path utilities
    //==========================================================================
    static std::string GetFilename(const std::string& filepath)
    {
        return std::filesystem::path(filepath).filename().string();
    }

    static bool EndsWith(const std::string& str, const std::string& suffix)
    {
        if (suffix.size() > str.size()) return false;
        return str.compare(str.size() - suffix.size(), suffix.size(), suffix) == 0;
    }

    //==========================================================================
    // Materials
    //==========================================================================
    const std::shared_ptr<Material>& Model::GetMaterialForMesh(size_t meshIndex) const
    {
        if (meshIndex < m_MeshMaterialIndices.size())
            return m_Materials[m_MeshMaterialIndices[meshIndex]];
        return m_Materials.back();
    }

    long Model::CountPartUsers() const
    {
        long users = 0;
        for (const auto& mesh : m_Meshes)
            users += mesh.use_count() - 1;
        for (const auto* textures : { &m_ColorTextures, &m_DataTextures })
        {
            for (const auto& texture : *textures)
                users += texture ? texture.use_count() - 1 : 0;
        }

        for (const auto& material : m_Materials)
        {
            users += material.use_count() - 1;

            // Our own materials use the textures too
            for (const auto* texture : { &material->BaseColorTexture, &material->MetallicRoughnessTexture,
                &material->NormalTexture, &material->OcclusionTexture, &material->EmissiveTexture })
            {
                if (*texture) users--;
            }
        }
        return users;
    }

    //==========================================================================
    // Accessor helpers
    //==========================================================================

    // Returns a typed pointer into the glTF binary buffer described by the accessor.
    // Returns nullptr and logs an error if any check fails.
    template<typename T>
    static const T* GetBufferData(const tinygltf::Model& model,
                                   const tinygltf::Accessor& accessor)
    {
        // The file must store the type that we read. glTF also allows integers, for example for UVs
        if constexpr (std::is_same_v<T, float>)
        {
            if (accessor.componentType != TINYGLTF_COMPONENT_TYPE_FLOAT)
            {
                VP_CORE_ERROR("Expected float data, but the accessor has component type {}", accessor.componentType);
                return nullptr;
            }
        }

        if (accessor.bufferView < 0 ||
            accessor.bufferView >= static_cast<int>(model.bufferViews.size()))
        {
            VP_CORE_ERROR("Accessor bufferView index {} out of range", accessor.bufferView);
            return nullptr;
        }

        const auto& bufferView = model.bufferViews[accessor.bufferView];

        if (bufferView.buffer < 0 ||
            bufferView.buffer >= static_cast<int>(model.buffers.size()))
        {
            VP_CORE_ERROR("BufferView buffer index {} out of range", bufferView.buffer);
            return nullptr;
        }

        const auto& buffer = model.buffers[bufferView.buffer];

        // Determine element size from accessor type (VEC3 = 3 floats, etc.)
        size_t componentsPerElement = 1;
        switch (accessor.type)
        {
            case TINYGLTF_TYPE_SCALAR: componentsPerElement = 1; break;
            case TINYGLTF_TYPE_VEC2:   componentsPerElement = 2; break;
            case TINYGLTF_TYPE_VEC3:   componentsPerElement = 3; break;
            case TINYGLTF_TYPE_VEC4:   componentsPerElement = 4; break;
            default: break;
        }
        size_t elementSize = componentsPerElement * sizeof(T);

        // Tightly packed data only — interleaved buffers (byteStride != 0) are not supported.
        if (bufferView.byteStride != 0 && bufferView.byteStride != elementSize)
        {
            VP_CORE_ERROR("Interleaved buffer (byteStride={}) not supported", bufferView.byteStride);
            return nullptr;
        }

        size_t totalOffset = bufferView.byteOffset + accessor.byteOffset;
        size_t requiredBytes = accessor.count * elementSize;

        if (totalOffset > buffer.data.size() ||
            totalOffset + requiredBytes > buffer.data.size())
        {
            VP_CORE_ERROR("Buffer data range exceeds buffer size");
            return nullptr;
        }

        return reinterpret_cast<const T*>(buffer.data.data() + totalOffset);
    }

    // Validates that an optional attribute accessor covers the expected vertex count.
    // Used before reading NORMAL, TEXCOORD_0, COLOR_0 — attributes that glTF does not require.
    static bool ValidateAttributeBuffer(
        const tinygltf::Model& gltfModel,
        const tinygltf::Accessor& accessor,
        size_t vertexCount,
        size_t componentsPerVertex,
        const std::string& attributeName)
    {
        if (accessor.bufferView < 0 ||
            accessor.bufferView >= static_cast<int>(gltfModel.bufferViews.size()))
        {
            VP_CORE_WARN("{} bufferView out of range, skipping", attributeName);
            return false;
        }

        const auto& bufferView = gltfModel.bufferViews[accessor.bufferView];

        if (bufferView.buffer < 0 ||
            bufferView.buffer >= static_cast<int>(gltfModel.buffers.size()))
        {
            VP_CORE_WARN("{} buffer out of range, skipping", attributeName);
            return false;
        }

        const auto& buffer  = gltfModel.buffers[bufferView.buffer];
        size_t totalOffset  = bufferView.byteOffset + accessor.byteOffset;
        size_t requiredBytes = vertexCount * componentsPerVertex * sizeof(float);

        if (totalOffset > buffer.data.size() ||
            requiredBytes > buffer.data.size() - totalOffset)
        {
            VP_CORE_WARN("{} buffer too small, skipping", attributeName);
            return false;
        }

        return true;
    }

    //==========================================================================
    // ModelLoader — inner class definition (Model.h only forward-declares this)
    //==========================================================================
    class Model::ModelLoader
    {
    public:
        static std::unique_ptr<Model> Load(const std::string& filepath);

    private:
        ModelLoader(Model* model, const std::string& filepath)
            : m_Model(model)
            , m_FilePath(filepath)
            , m_Directory(Paths::ToUtf8(Paths::Resolve(filepath).parent_path()))  // Chapter 55
        {}

        void LoadMaterials(const tinygltf::Model& gltfModel);
        void LoadMeshes(const tinygltf::Model& gltfModel);
        void LoadNodes(const tinygltf::Model& gltfModel);
        void LoadIndices(const tinygltf::Model& gltfModel,
                         const tinygltf::Accessor& accessor,
                         std::vector<unsigned int>& indices);

        std::shared_ptr<Texture> LoadTexture(const tinygltf::Model& gltfModel,
                                             int textureIndex, TextureUse use);

        Model*      m_Model;
        std::string m_FilePath;  // Names the textures inside a .glb file (Chapter 54)
        std::string m_Directory;

        // Where the meshes of each glTF mesh are in m_Meshes. A glTF mesh can become several of ours
        struct MeshRange { size_t First; size_t Count; };
        std::vector<MeshRange> m_MeshRanges;
    };

    //==========================================================================
    // Model public interface — delegates to ModelLoader
    //==========================================================================
    std::unique_ptr<Model> Model::LoadFromFile(const std::string& filepath)
    {
        return ModelLoader::Load(filepath);
    }

    std::unique_ptr<Model> Model::ModelLoader::Load(const std::string& filepath)
    {
        VP_CORE_INFO("Loading model: {}", filepath);

        const std::filesystem::path path = Paths::Resolve(filepath);  // Chapter 55
        const std::string file = Paths::ToUtf8(path);
        if (!Files::Exists(path))
        {
            VP_CORE_ERROR("Model file not found: {} ({})", filepath, file);
            return nullptr;
        }

        tinygltf::Model   gltfModel;
        tinygltf::TinyGLTF loader;
        std::string err, warn;
        bool success = false;

        // Chapter 73d: tinygltf opens the model and the files next to it with these functions
        const auto toPath = [](const std::string& text) { return std::filesystem::path(std::u8string(text.begin(), text.end())); };
        tinygltf::FsCallbacks files{};
        files.FileExists = [toPath](const std::string& name, void*) { return Files::Exists(toPath(name)); };
        files.ExpandFilePath = [](const std::string& name, void*) { return name; };
        files.ReadWholeFile = [toPath](std::vector<unsigned char>* out, std::string* error, const std::string& name, void*)
        {
            const std::optional<std::string> data = Files::Read(toPath(name));
            if (data) out->assign(data->begin(), data->end());
            else if (error) *error += "Cannot read " + name + "\n";
            return data.has_value();
        };
        // It wants all five, also for what we do not need. The size is only there to refuse large files
        files.WriteWholeFile = [](std::string*, const std::string&, const std::vector<unsigned char>&, void*) { return false; };
        files.GetFileSizeInBytes = [](size_t* size, std::string*, const std::string&, void*) { *size = 0; return true; };
        loader.SetFsCallbacks(files);

        if (EndsWith(filepath, ".glb"))
            success = loader.LoadBinaryFromFile(&gltfModel, &err, &warn, file);
        else if (EndsWith(filepath, ".gltf"))
            success = loader.LoadASCIIFromFile(&gltfModel, &err, &warn, file);
        else
        {
            VP_CORE_ERROR("Unsupported format: {}", filepath);
            return nullptr;
        }

        if (!warn.empty()) VP_CORE_WARN("glTF warning: {}", warn);
        if (!err.empty())  VP_CORE_ERROR("glTF error: {}", err);

        if (!success)
        {
            VP_CORE_ERROR("Failed to parse: {}", filepath);
            return nullptr;
        }

        auto model = std::unique_ptr<Model>(new Model());
        model->m_Name = GetFilename(filepath);

        ModelLoader modelLoader(model.get(), filepath);
        modelLoader.LoadMaterials(gltfModel);  // fills m_Materials — must run before LoadMeshes
        modelLoader.LoadMeshes(gltfModel);
        modelLoader.LoadNodes(gltfModel);

        VP_CORE_INFO("Loaded '{}': {} mesh(es)", model->m_Name, model->m_Meshes.size());
        return model;
    }

    void Model::ModelLoader::LoadMaterials(const tinygltf::Model& gltfModel)
    {
        for (const auto& gltfMat : gltfModel.materials)
        {
            Material material;
            material.Name = gltfMat.name.empty() ? "Material" : gltfMat.name;

            const auto& pbr = gltfMat.pbrMetallicRoughness;

            // Base color
            material.BaseColor = glm::vec4(
                static_cast<float>(pbr.baseColorFactor[0]),
                static_cast<float>(pbr.baseColorFactor[1]),
                static_cast<float>(pbr.baseColorFactor[2]),
                static_cast<float>(pbr.baseColorFactor[3])
            );

            // glTF factors map directly to our u_Metallic and u_Roughness uniforms.
            material.Metallic = static_cast<float>(pbr.metallicFactor);
            material.Roughness = static_cast<float>(pbr.roughnessFactor);

            // Base color texture
            if (pbr.baseColorTexture.index >= 0)
                material.BaseColorTexture = LoadTexture(gltfModel, pbr.baseColorTexture.index, TextureUse::Color);

            // Metallic-roughness texture
            if (pbr.metallicRoughnessTexture.index >= 0)
                material.MetallicRoughnessTexture = LoadTexture(gltfModel, pbr.metallicRoughnessTexture.index, TextureUse::Data);

            // Normal texture
            if (gltfMat.normalTexture.index >= 0)
                material.NormalTexture = LoadTexture(gltfModel, gltfMat.normalTexture.index, TextureUse::Data);

            // Occlusion texture
            if (gltfMat.occlusionTexture.index >= 0)
                material.OcclusionTexture = LoadTexture(gltfModel, gltfMat.occlusionTexture.index, TextureUse::Data);

            // Emissive texture and color
            if (gltfMat.emissiveTexture.index >= 0)
                material.EmissiveTexture = LoadTexture(gltfModel, gltfMat.emissiveTexture.index, TextureUse::Color);
            material.EmissiveFactor = glm::vec3(
                static_cast<float>(gltfMat.emissiveFactor[0]),
                static_cast<float>(gltfMat.emissiveFactor[1]),
                static_cast<float>(gltfMat.emissiveFactor[2])
            );

            // Alpha mode
            if (gltfMat.alphaMode == "MASK")
            {
                material.Alpha = Material::AlphaMode::Mask;
                material.AlphaCutoff = static_cast<float>(gltfMat.alphaCutoff);
            }
            else if (gltfMat.alphaMode == "BLEND")
            {
                material.Alpha = Material::AlphaMode::Blend;
            }

            material.DoubleSided = gltfMat.doubleSided;

            m_Model->m_Materials.push_back(std::make_shared<Material>(std::move(material)));
        }

        // For meshes without a material. Each model has its own, so a change does not reach the other models
        m_Model->m_Materials.push_back(std::make_shared<Material>(glm::vec4(0.8f, 0.8f, 0.8f, 1.0f)));
    }

    std::shared_ptr<Texture> Model::ModelLoader::LoadTexture(
        const tinygltf::Model& gltfModel, int textureIndex, TextureUse use)
    {
        if (textureIndex < 0 ||
            textureIndex >= static_cast<int>(gltfModel.textures.size()))
            return nullptr;

        // Several materials can use the same texture
        auto& textures = use == TextureUse::Color ? m_Model->m_ColorTextures : m_Model->m_DataTextures;
        textures.resize(gltfModel.textures.size());
        if (textures[textureIndex])
            return textures[textureIndex];

        const auto& texture = gltfModel.textures[textureIndex];

        if (texture.source < 0 ||
            texture.source >= static_cast<int>(gltfModel.images.size()))
            return nullptr;

        const auto& image = gltfModel.images[texture.source];
        std::shared_ptr<Texture> tex;

        if (!image.image.empty())
        {
            // Pixel data already decoded by tinygltf. Texture expects 8 bits per channel
            if (image.bits != 8)
            {
                VP_CORE_WARN("Skipping a glTF texture with {} bits per channel", image.bits);
                return nullptr;
            }

            tex = std::make_shared<Texture>(
                image.image.data(),
                image.width,
                image.height,
                image.component,
                use
            );
            VP_CORE_TRACE("Loaded glTF texture: {}x{}", image.width, image.height);
        }
        else if (!image.uri.empty())
        {
            // Not decoded: try the file. The path is relative to the model directory
            std::string fullPath = m_Directory.empty()
                ? image.uri
                : m_Directory + "/" + image.uri;

            // Texture(path) flips the image, but glTF images must not be flipped. So decode it here
            int width = 0, height = 0, channels = 0;
            const std::string data = Files::Read(std::u8string(fullPath.begin(), fullPath.end())).value_or("");  // Chapter 73d
            unsigned char* pixels = stbi_load_from_memory(reinterpret_cast<const unsigned char*>(data.data()), static_cast<int>(data.size()), &width, &height, &channels, 4);
            if (pixels)
            {
                tex = std::make_shared<Texture>(pixels, width, height, 4, use);
                stbi_image_free(pixels);
                VP_CORE_TRACE("Loaded external texture: {}", image.uri);
            }
            else
            {
                VP_CORE_ERROR("Failed to load external texture: {}", fullPath);
            }
        }

        if (tex)
        {
            tex->SetName(image.uri.empty() ? m_FilePath + ", texture " + std::to_string(textureIndex) : image.uri);
            textures[textureIndex] = tex;
        }

        return tex;
    }

    void Model::ModelLoader::LoadMeshes(const tinygltf::Model& gltfModel)
    {
        for (const auto& gltfMesh : gltfModel.meshes)
        {
            const size_t firstMesh = m_Model->m_Meshes.size();

            for (size_t part = 0; part < gltfMesh.primitives.size(); part++)
            {
                const auto& primitive = gltfMesh.primitives[part];

                // We only handle triangle primitives.
                // mode == -1 means the default, which is triangles.
                if (primitive.mode != TINYGLTF_MODE_TRIANGLES && primitive.mode != -1)
                {
                    VP_CORE_WARN("Skipping non-triangle primitive in '{}'", gltfMesh.name);
                    continue;
                }

                //--------------------------------------------------------------
                // POSITION — required
                //--------------------------------------------------------------
                if (primitive.attributes.find("POSITION") == primitive.attributes.end())
                {
                    VP_CORE_ERROR("Primitive in '{}' missing POSITION", gltfMesh.name);
                    continue;
                }

                int posIdx = primitive.attributes.at("POSITION");
                if (posIdx < 0 || posIdx >= static_cast<int>(gltfModel.accessors.size()))
                {
                    VP_CORE_ERROR("POSITION accessor index out of range");
                    continue;
                }

                const auto& posAccessor = gltfModel.accessors[posIdx];
                const float* positions  = GetBufferData<float>(gltfModel, posAccessor);
                if (!positions)
                {
                    VP_CORE_ERROR("Failed to read POSITION data");
                    continue;
                }

                size_t vertexCount = posAccessor.count;

                //--------------------------------------------------------------
                // NORMAL — optional
                // Default: glm::vec3(0, 1, 0) — facing up.
                // This will shade incorrectly on most models but will not crash.
                //--------------------------------------------------------------
                const float* normals = nullptr;
                if (primitive.attributes.find("NORMAL") != primitive.attributes.end())
                {
                    int normIdx = primitive.attributes.at("NORMAL");
                    if (normIdx >= 0 && normIdx < static_cast<int>(gltfModel.accessors.size()))
                    {
                        const auto& normAccessor = gltfModel.accessors[normIdx];
                        if (ValidateAttributeBuffer(gltfModel, normAccessor, vertexCount, 3, "NORMAL"))
                            normals = GetBufferData<float>(gltfModel, normAccessor);
                    }
                }

                //--------------------------------------------------------------
                // TEXCOORD_0 — optional
                // Default: glm::vec2(0, 0) — samples top-left corner of any texture.
                //--------------------------------------------------------------
                const float* texCoords = nullptr;
                if (primitive.attributes.find("TEXCOORD_0") != primitive.attributes.end())
                {
                    int uvIdx = primitive.attributes.at("TEXCOORD_0");
                    if (uvIdx >= 0 && uvIdx < static_cast<int>(gltfModel.accessors.size()))
                    {
                        const auto& uvAccessor = gltfModel.accessors[uvIdx];
                        if (ValidateAttributeBuffer(gltfModel, uvAccessor, vertexCount, 2, "TEXCOORD_0"))
                            texCoords = GetBufferData<float>(gltfModel, uvAccessor);
                    }
                }

                //--------------------------------------------------------------
                // COLOR_0 — optional, vec3 or vec4
                // Default: white, which leaves the base color unchanged.
                //--------------------------------------------------------------
                const float* colors = nullptr;
                int colorComponents = 0;
                if (primitive.attributes.find("COLOR_0") != primitive.attributes.end())
                {
                    int colorIdx = primitive.attributes.at("COLOR_0");
                    if (colorIdx >= 0 && colorIdx < static_cast<int>(gltfModel.accessors.size()))
                    {
                        const auto& colorAccessor = gltfModel.accessors[colorIdx];
                        colorComponents = (colorAccessor.type == TINYGLTF_TYPE_VEC4) ? 4 : 3;
                        if (colorAccessor.componentType != TINYGLTF_COMPONENT_TYPE_FLOAT)
                            VP_CORE_WARN("Integer COLOR_0 is not supported, using white");
                        else if (ValidateAttributeBuffer(gltfModel, colorAccessor, vertexCount, colorComponents, "COLOR_0"))
                            colors = GetBufferData<float>(gltfModel, colorAccessor);
                    }
                }

                //--------------------------------------------------------------
                // TANGENT — optional (Chapter 34)
                // vec4: xyz = tangent direction, w = handedness sign
                //--------------------------------------------------------------
                const float* tangents = nullptr;
                if (primitive.attributes.find("TANGENT") != primitive.attributes.end())
                {
                    int tanIdx = primitive.attributes.at("TANGENT");
                    if (tanIdx >= 0 && tanIdx < static_cast<int>(gltfModel.accessors.size()))
                    {
                        const auto& tanAccessor = gltfModel.accessors[tanIdx];
                        if (ValidateAttributeBuffer(gltfModel, tanAccessor, vertexCount, 4, "TANGENT"))
                            tangents = GetBufferData<float>(gltfModel, tanAccessor);
                    }
                }

                //--------------------------------------------------------------
                // Build vertex array
                //--------------------------------------------------------------
                std::vector<Vertex> vertices;
                vertices.reserve(vertexCount);

                for (size_t i = 0; i < vertexCount; i++)
                {
                    Vertex v;

                    v.Position = glm::vec4(
                        positions[i * 3 + 0],
                        positions[i * 3 + 1],
                        positions[i * 3 + 2],
                        1.0f
                    );

                    v.Normal = normals
                        ? glm::vec3(normals[i * 3 + 0], normals[i * 3 + 1], normals[i * 3 + 2])
                        : glm::vec3(0.0f, 1.0f, 0.0f);

                    v.TexCoords = texCoords
                        ? glm::vec2(texCoords[i * 2 + 0], texCoords[i * 2 + 1])
                        : glm::vec2(0.0f);

                    // The material color is applied at render time
                    v.Color = colors
                        ? glm::vec4(
                            colors[i * colorComponents + 0],
                            colors[i * colorComponents + 1],
                            colors[i * colorComponents + 2],
                            colorComponents == 4 ? colors[i * colorComponents + 3] : 1.0f)
                        : glm::vec4(1.0f);

                    if (tangents)
                    {
                        v.Tangent = glm::vec3(
                            tangents[i * 4 + 0],
                            tangents[i * 4 + 1],
                            tangents[i * 4 + 2]
                        );
                        float handedness = tangents[i * 4 + 3];  // +1 or -1
                        v.Bitangent = glm::cross(v.Normal, v.Tangent) * handedness;
                    }

                    vertices.push_back(v);
                }

                //--------------------------------------------------------------
                // Build index array
                //--------------------------------------------------------------
                std::vector<unsigned int> indices;

                if (primitive.indices >= 0 &&
                    primitive.indices < static_cast<int>(gltfModel.accessors.size()))
                {
                    LoadIndices(gltfModel, gltfModel.accessors[primitive.indices], indices);
                }
                else
                {
                    // Non-indexed geometry — generate sequential indices
                    indices.reserve(vertexCount);
                    for (size_t i = 0; i < vertexCount; i++)
                        indices.push_back(static_cast<unsigned int>(i));
                }

                // Chapter 34: Compute tangents if not provided by glTF
                if (!tangents && !vertices.empty() && !indices.empty())
                {
                    // Same edge/deltaUV method as in the Mesh factory methods, but without the handedness test
                    for (auto& v : vertices)
                    {
                        v.Tangent = glm::vec3(0.0f);
                        v.Bitangent = glm::vec3(0.0f);
                    }

                    for (size_t ti = 0; ti + 2 < indices.size(); ti += 3)
                    {
                        Vertex& v0 = vertices[indices[ti + 0]];
                        Vertex& v1 = vertices[indices[ti + 1]];
                        Vertex& v2 = vertices[indices[ti + 2]];

                        glm::vec3 edge1 = glm::vec3(v1.Position) - glm::vec3(v0.Position);
                        glm::vec3 edge2 = glm::vec3(v2.Position) - glm::vec3(v0.Position);
                        glm::vec2 dUV1 = v1.TexCoords - v0.TexCoords;
                        glm::vec2 dUV2 = v2.TexCoords - v0.TexCoords;

                        float det = dUV1.x * dUV2.y - dUV2.x * dUV1.y;
                        if (std::abs(det) < 1e-8f) continue;
                        float invDet = 1.0f / det;

                        glm::vec3 tan;
                        tan.x = invDet * (dUV2.y * edge1.x - dUV1.y * edge2.x);
                        tan.y = invDet * (dUV2.y * edge1.y - dUV1.y * edge2.y);
                        tan.z = invDet * (dUV2.y * edge1.z - dUV1.y * edge2.z);

                        v0.Tangent += tan; v1.Tangent += tan; v2.Tangent += tan;
                    }

                    for (auto& v : vertices)
                    {
                        const glm::vec3& n = v.Normal;
                        glm::vec3& t = v.Tangent;
                        if (glm::length(t) < 1e-6f)
                        {
                            t = (std::abs(n.x) < 0.9f)
                                ? glm::normalize(glm::cross(n, glm::vec3(1, 0, 0)))
                                : glm::normalize(glm::cross(n, glm::vec3(0, 1, 0)));
                        }
                        t = glm::normalize(t - n * glm::dot(n, t));
                        v.Bitangent = glm::cross(n, t);
                    }
                }

                m_Model->m_Meshes.push_back(std::make_shared<Mesh>(vertices, indices));

                // Numbers of the file, not ours: they stay the same when we skip a part (Chapter 56)
                std::string name = "mesh/" + std::to_string(m_MeshRanges.size());
                if (part > 0)
                    name += "/" + std::to_string(part);
                m_Model->m_MeshParts.push_back(name);

                size_t materialIndex = m_Model->m_Materials.size() - 1;  // The one for meshes without a material
                if (primitive.material >= 0)
                {
                    size_t matIdx = static_cast<size_t>(primitive.material);
                    if (matIdx < m_Model->m_Materials.size())
                        materialIndex = matIdx;
                    else
                        VP_CORE_WARN("Material index {} out of bounds, using default", matIdx);
                }
                m_Model->m_MeshMaterialIndices.push_back(materialIndex);
            }

            m_MeshRanges.push_back({ firstMesh, m_Model->m_Meshes.size() - firstMesh });
        }
    }

    void Model::ModelLoader::LoadNodes(const tinygltf::Model& gltfModel)
    {
        auto& nodes = m_Model->m_Nodes;
        const int nodeCount = static_cast<int>(gltfModel.nodes.size());
        nodes.resize(nodeCount);

        for (int i = 0; i < nodeCount; i++)
        {
            const auto& gltfNode = gltfModel.nodes[i];
            Node& node = nodes[i];
            node.Name = gltfNode.name.empty() ? "Node " + std::to_string(i) : gltfNode.name;

            // A node has either a matrix or the three single parts. Missing parts change nothing
            if (gltfNode.matrix.size() == 16)
            {
                node.Local = Transform::FromMatrix(glm::mat4(glm::make_mat4(gltfNode.matrix.data())));
            }
            else
            {
                if (gltfNode.rotation.size() == 4)
                {
                    // glTF stores a quaternion as x, y, z, w. The constructor of glm starts with w
                    const auto& r = gltfNode.rotation;
                    node.Local = Transform::FromMatrix(glm::mat4(glm::mat4_cast(glm::dquat(r[3], r[0], r[1], r[2]))));
                }
                if (gltfNode.translation.size() == 3)
                    node.Local.Position = glm::vec3(glm::make_vec3(gltfNode.translation.data()));
                if (gltfNode.scale.size() == 3)
                    node.Local.Scale = glm::vec3(glm::make_vec3(gltfNode.scale.data()));
            }

            if (gltfNode.mesh >= 0 && gltfNode.mesh < static_cast<int>(m_MeshRanges.size()))
            {
                node.FirstMesh = m_MeshRanges[gltfNode.mesh].First;
                node.MeshCount = m_MeshRanges[gltfNode.mesh].Count;
            }

            // The file lists the children of a node, we store the parent
            for (int child : gltfNode.children)
            {
                if (child < 0 || child >= nodeCount || nodes[child].Parent != -1)
                {
                    VP_CORE_WARN("Node '{}' has an invalid child {}", node.Name, child);
                    continue;
                }
                nodes[child].Parent = i;
            }
        }
    }

    void Model::ModelLoader::LoadIndices(
        const tinygltf::Model& gltfModel,
        const tinygltf::Accessor& accessor,
        std::vector<unsigned int>& indices)
    {
        if (accessor.bufferView < 0 ||
            accessor.bufferView >= static_cast<int>(gltfModel.bufferViews.size()))
        {
            VP_CORE_ERROR("Index accessor bufferView out of range");
            return;
        }

        const auto& bufferView = gltfModel.bufferViews[accessor.bufferView];

        if (bufferView.buffer < 0 ||
            bufferView.buffer >= static_cast<int>(gltfModel.buffers.size()))
        {
            VP_CORE_ERROR("Index bufferView buffer out of range");
            return;
        }

        const auto& buffer  = gltfModel.buffers[bufferView.buffer];
        size_t totalOffset  = bufferView.byteOffset + accessor.byteOffset;

        size_t componentSize = 0;
        switch (accessor.componentType)
        {
            case TINYGLTF_COMPONENT_TYPE_UNSIGNED_BYTE:  componentSize = 1; break;
            case TINYGLTF_COMPONENT_TYPE_UNSIGNED_SHORT: componentSize = 2; break;
            case TINYGLTF_COMPONENT_TYPE_UNSIGNED_INT:   componentSize = 4; break;
            default:
                VP_CORE_ERROR("Unsupported index component type: {}", accessor.componentType);
                return;
        }

        if (totalOffset > buffer.data.size() ||
            accessor.count * componentSize > buffer.data.size() - totalOffset)
        {
            VP_CORE_ERROR("Index buffer out of bounds");
            return;
        }

        const void* dataPtr = buffer.data.data() + totalOffset;
        indices.reserve(accessor.count);

        switch (accessor.componentType)
        {
            case TINYGLTF_COMPONENT_TYPE_UNSIGNED_BYTE:
            {
                const uint8_t* buf = static_cast<const uint8_t*>(dataPtr);
                for (size_t i = 0; i < accessor.count; i++)
                    indices.push_back(static_cast<unsigned int>(buf[i]));
                break;
            }
            case TINYGLTF_COMPONENT_TYPE_UNSIGNED_SHORT:
            {
                const uint16_t* buf = static_cast<const uint16_t*>(dataPtr);
                for (size_t i = 0; i < accessor.count; i++)
                    indices.push_back(static_cast<unsigned int>(buf[i]));
                break;
            }
            case TINYGLTF_COMPONENT_TYPE_UNSIGNED_INT:
            {
                const uint32_t* buf = static_cast<const uint32_t*>(dataPtr);
                for (size_t i = 0; i < accessor.count; i++)
                    indices.push_back(buf[i]);
                break;
            }
        }
    }

}  // namespace VizEngine
