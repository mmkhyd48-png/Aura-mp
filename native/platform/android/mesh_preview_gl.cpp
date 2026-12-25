#include "mesh_preview_gl.hpp"
#include "aura/mesh_preview.hpp"

#include <GLES3/gl3.h>
#include <stdexcept>
#include <unordered_map>
#include <list>
#include <cmath>

namespace aura {
namespace {
GLuint shader(GLenum kind, const char* source) {
    const auto result = glCreateShader(kind);
    glShaderSource(result, 1, &source, nullptr);
    glCompileShader(result);
    GLint ok = GL_FALSE;
    glGetShaderiv(result, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        glDeleteShader(result);
        throw std::runtime_error("Preview shader compilation failed");
    }
    return result;
}

struct Pipeline {
    GLuint program=0, vertex=0, fragment=0, vao=0, buffer=0;
    GLuint waterProgram=0, waterVertex=0, waterFragment=0;
    GLuint skyProgram=0, skyVertex=0, skyFragment=0;
};
thread_local Pipeline cached;
struct CachedTexture { rw::Texture source; GLuint id; };
thread_local std::list<CachedTexture> textureCache;
thread_local std::size_t textureBytes=0;
thread_local std::vector<float> vertexScratch;
thread_local std::size_t vertexCapacity = 0;
constexpr std::size_t textureBudget=32u*1024u*1024u;
void uploadTexture(const rw::Texture& texture, GLuint id) {
    glBindTexture(GL_TEXTURE_2D,id);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,texture.width,texture.height,0,GL_RGBA,GL_UNSIGNED_BYTE,texture.rgba.data());
    if(glGetError()!=GL_NO_ERROR) throw std::runtime_error("Texture upload failed");
}
void bindCachedTexture(const rw::Texture& texture) {
    for(auto it=textureCache.begin();it!=textureCache.end();++it) {
        const auto& old=it->source;
        if((old.name==texture.name || (old.content_hash && old.content_hash==texture.content_hash)) && old.width==texture.width && old.height==texture.height && old.rgba==texture.rgba) {
            glBindTexture(GL_TEXTURE_2D,it->id);
            textureCache.splice(textureCache.begin(),textureCache,it);
            return;
        }
    }
    while(!textureCache.empty() && (textureBytes>textureBudget-texture.rgba.size() || textureCache.size()>=256)) {
        const auto& old=textureCache.back();
        glDeleteTextures(1,&old.id);
        textureBytes-=old.source.rgba.size();
        textureCache.pop_back();
    }
    GLuint id=0;
    glGenTextures(1,&id);
    if(!id) throw std::runtime_error("Texture allocation failed");
    try {
        uploadTexture(texture,id);
        textureCache.push_front({texture,id});
        textureBytes+=texture.rgba.size();
    } catch(...) { glDeleteTextures(1,&id); throw; }
}
struct FrameResources : Pipeline {
    bool ownsPipeline=true;
    std::unordered_map<std::size_t, GLuint> textures;
    ~FrameResources() {
        glUseProgram(0);
        if (ownsPipeline) {
        glDeleteProgram(program);
            glDeleteProgram(waterProgram); glDeleteShader(waterVertex); glDeleteShader(waterFragment);
            glDeleteProgram(skyProgram); glDeleteShader(skyVertex); glDeleteShader(skyFragment);
        glDeleteShader(vertex);
        glDeleteShader(fragment);
        glDeleteVertexArrays(1, &vao);
        glDeleteBuffers(1, &buffer);
        }
        for (const auto& entry : textures) glDeleteTextures(1, &entry.second);
    }
};
}  // namespace

void reset_gl_gameplay_context() { cached = {}; textureCache.clear(); textureBytes=0; vertexCapacity=0; }

void uploadVertices(GLenum target, const void* data, std::size_t bytes) {
    if (bytes > vertexCapacity) {
        vertexCapacity = std::max(bytes, vertexCapacity ? vertexCapacity * 2 : std::size_t(4096));
        glBufferData(target, static_cast<GLsizeiptr>(vertexCapacity), nullptr, GL_DYNAMIC_DRAW);
    }
    glBufferSubData(target, 0, static_cast<GLsizeiptr>(bytes), data);
}

void draw_gl_preview(const PreviewScene& scene, int width, int height, bool persistent) {
    if (!glGetString(GL_VERSION) || width <= 0 || height <= 0) {
        throw std::runtime_error("Preview requires a current GLES surface and RGBA8 texture");
    }
    FrameResources resources;
    if (persistent && cached.program) {
        static_cast<Pipeline&>(resources)=cached;
        resources.ownsPipeline=false;
    } else {
    vertexCapacity=0;
    resources.vertex = shader(GL_VERTEX_SHADER, R"(#version 300 es
layout(location=0) in vec4 point;
layout(location=1) in vec4 attributes;
out mediump vec2 uv;
out mediump float light;
out mediump float viewDistance;
void main() { uv = attributes.xy; light = attributes.z; viewDistance = max(point.w, 0.0); gl_Position = point; }
)");
    resources.fragment = shader(GL_FRAGMENT_SHADER, R"(#version 300 es
precision mediump float;
in mediump vec2 uv;
in mediump float light;
in mediump float viewDistance;
uniform sampler2D atlas;
uniform vec3 fogColor;
uniform float fogDensity;
out vec4 color;
void main() {
    vec4 base = texture(atlas, uv) * vec4(vec3(light), 1.0);
    if (base.a < 0.05) discard;
    float fog = clamp(1.0 - exp(-viewDistance * fogDensity), 0.0, 0.85);
    color = mix(base, vec4(fogColor, 1.0), fog);
}
)");
    resources.program = glCreateProgram();
    glAttachShader(resources.program, resources.vertex);
    glAttachShader(resources.program, resources.fragment);
    glLinkProgram(resources.program);
    GLint ok = GL_FALSE;
    glGetProgramiv(resources.program, GL_LINK_STATUS, &ok);
    if (!ok) throw std::runtime_error("Preview program link failed");

    glGenVertexArrays(1, &resources.vao);
    glBindVertexArray(resources.vao);
    glGenBuffers(1, &resources.buffer);
    glBindBuffer(GL_ARRAY_BUFFER, resources.buffer);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 4, GL_FLOAT, GL_FALSE, preview_vertex_floats * sizeof(float), nullptr);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, preview_vertex_floats * sizeof(float),
                          reinterpret_cast<const void*>(4 * sizeof(float)));

    // A real timecyc top/bottom gradient instead of a single debug clear
    // colour. The full-screen triangle has no world geometry or textures.
    resources.skyVertex=shader(GL_VERTEX_SHADER,R"(#version 300 es
out mediump float skyHeight;
void main(){
    vec2 p=vec2(float((gl_VertexID << 1) & 2),float(gl_VertexID & 2));
    skyHeight=p.y;
    gl_Position=vec4(p*2.0-1.0,1.0,1.0);
}
)");
    resources.skyFragment=shader(GL_FRAGMENT_SHADER,R"(#version 300 es
precision mediump float;
in mediump float skyHeight;
uniform vec3 skyTop;
uniform vec3 skyBottom;
out vec4 color;
void main(){
    color=vec4(mix(skyBottom,skyTop,smoothstep(0.35,1.0,skyHeight)),1.0);
}
)");
    resources.skyProgram=glCreateProgram();
    glAttachShader(resources.skyProgram,resources.skyVertex);glAttachShader(resources.skyProgram,resources.skyFragment);
    glLinkProgram(resources.skyProgram);
    glGetProgramiv(resources.skyProgram,GL_LINK_STATUS,&ok);
    if(!ok)throw std::runtime_error("Sky shader link failed");
    if (persistent) { cached=static_cast<Pipeline&>(resources); resources.ownsPipeline=false; }
    }
    glBindVertexArray(resources.vao);
    glBindBuffer(GL_ARRAY_BUFFER, resources.buffer);
    glActiveTexture(GL_TEXTURE0);
    glUseProgram(resources.program);
    glUniform1i(glGetUniformLocation(resources.program, "atlas"), 0);
    glUniform3fv(glGetUniformLocation(resources.program, "fogColor"), 1, scene.lighting.fog_color.data());
    glUniform1f(glGetUniformLocation(resources.program, "fogDensity"), scene.lighting.fog_density);
    glViewport(0, 0, width, height);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);
    glDepthMask(GL_TRUE);
    glDisable(GL_CULL_FACE);
    glDisable(GL_BLEND);
    // Use the environment state supplied by GameplayWorld instead of a fixed
    // debug clear colour.  The phase term gives the water/sky transition a
    // subtle animated lift while remaining deterministic for screenshots.
    const float horizon = 0.35f + 0.08f * std::sin(scene.lighting.water_phase);
    const auto& top = scene.lighting.sky_top;
    const auto& bottom = scene.lighting.sky_bottom;
    glClearColor(top[0] * (1.0f - horizon) + bottom[0] * horizon,
                 top[1] * (1.0f - horizon) + bottom[1] * horizon,
                 top[2] * (1.0f - horizon) + bottom[2] * horizon, 1);
    glClearDepthf(1);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glDisable(GL_DEPTH_TEST);
    glDepthMask(GL_FALSE);
    glUseProgram(resources.skyProgram);
    glDisableVertexAttribArray(0); glDisableVertexAttribArray(1);
    glUniform3fv(glGetUniformLocation(resources.skyProgram,"skyTop"),1,top.data());
    glUniform3fv(glGetUniformLocation(resources.skyProgram,"skyBottom"),1,bottom.data());
    glDrawArrays(GL_TRIANGLES,0,3);
    glEnableVertexAttribArray(0); glEnableVertexAttribArray(1);
    glDepthMask(GL_TRUE);
    glEnable(GL_DEPTH_TEST);
    glUseProgram(resources.program);
    const double aspect=double(width)/height;
    vertexScratch.clear();
    std::size_t total=0;
    for(const auto& batch:scene.batches) {
        if(batch.vertices.size()%preview_vertex_floats || batch.vertices.size()>32u*1024u*1024u-total)
            throw std::runtime_error("Preview frame vertex budget exceeded");
        total+=batch.vertices.size();
    }
    vertexScratch.reserve(total);
    for(const auto& batch:scene.batches) {
        const auto start=vertexScratch.size();
        vertexScratch.insert(vertexScratch.end(),batch.vertices.begin(),batch.vertices.end());
        for(std::size_t i=start;i<vertexScratch.size();i+=preview_vertex_floats) {
            vertexScratch[i]/=std::max(1.0,aspect);
            vertexScratch[i+1]*=std::min(1.0,aspect);
        }
    }
    if(!vertexScratch.empty())uploadVertices(GL_ARRAY_BUFFER,vertexScratch.data(),vertexScratch.size()*sizeof(float));
    GLint first=0;
    for (const auto& batch : scene.batches) {
        const auto& texture = scene.textures.at(batch.texture);
        if(persistent && texture.rgba.size()<=textureBudget) {
            bindCachedTexture(texture);
        } else {
        auto entry = resources.textures.try_emplace(batch.texture, 0);
        if (entry.second) {
            glGenTextures(1, &entry.first->second);
            if (!entry.first->second) throw std::runtime_error("Texture allocation failed");
            glBindTexture(GL_TEXTURE_2D, entry.first->second);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, texture.width, texture.height, 0,
                         GL_RGBA, GL_UNSIGNED_BYTE, texture.rgba.data());
        } else {
            glBindTexture(GL_TEXTURE_2D, entry.first->second);
        }
        }
        const auto count=static_cast<GLsizei>(batch.vertices.size()/preview_vertex_floats);
        glDrawArrays(GL_TRIANGLES,first,count);
        first+=count;
    }
    if (scene.water_vertices.size() >= 3*preview_vertex_floats) {
        // Geometry is projected from real WaterDat coordinates by GameplayWorld.
        auto water=fit_preview_batch({0,scene.water_vertices},aspect);
        if(!resources.waterProgram) {
            const char* vs="#version 300 es\nlayout(location=0) in vec4 p; void main(){gl_Position=p;}";
            const char* fs="#version 300 es\nprecision mediump float; uniform vec3 waterColor; out vec4 c; void main(){c=vec4(waterColor,0.48);}";
            resources.waterVertex=shader(GL_VERTEX_SHADER,vs);
            resources.waterFragment=shader(GL_FRAGMENT_SHADER,fs);
            resources.waterProgram=glCreateProgram();
            glAttachShader(resources.waterProgram,resources.waterVertex); glAttachShader(resources.waterProgram,resources.waterFragment);
            glLinkProgram(resources.waterProgram);GLint ok=GL_FALSE;glGetProgramiv(resources.waterProgram,GL_LINK_STATUS,&ok);
            if(!ok)throw std::runtime_error("Water preview program link failed");
            if(persistent)cached=static_cast<Pipeline&>(resources);
        }
        glUseProgram(resources.waterProgram); glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA); glDepthMask(GL_FALSE);
        glUniform3f(glGetUniformLocation(resources.waterProgram,"waterColor"),scene.lighting.sky_bottom[0]*0.35f,scene.lighting.sky_bottom[1]*0.65f,scene.lighting.sky_bottom[2]);
        uploadVertices(GL_ARRAY_BUFFER,water.data(),water.size()*sizeof(float));
        glDrawArrays(GL_TRIANGLES,0,static_cast<GLsizei>(water.size()/preview_vertex_floats));
        glDepthMask(GL_TRUE);glDisable(GL_BLEND);
    }
    if (glGetError() != GL_NO_ERROR) throw std::runtime_error("Preview GLES draw failed");
}
}  // namespace aura
