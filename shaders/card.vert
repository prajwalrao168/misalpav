#version 450

struct CardInstance {
    vec2 pos;
    vec2 size;
    vec4 color;
};

layout(std430, set = 0, binding = 0) readonly buffer CardBuffer {
    CardInstance cards[];
};

layout(std140, set = 1, binding = 0) uniform ViewParams {
    vec2 viewport_size;
    float scroll_y;
    float pad;
};

const vec2 corners[6] = vec2[](
    vec2(1.0, 1.0),
    vec2(0.0, 1.0),
    vec2(0.0, 0.0),
    vec2(0.0, 0.0),
    vec2(1.0, 0.0),
    vec2(1.0, 1.0)
);

layout(location = 0) out vec4 v_color;

void main() {
    CardInstance card = cards[gl_InstanceIndex];
    vec2 pixel_pos = card.pos + corners[gl_VertexIndex] * card.size;
    vec2 screen_pos = vec2(pixel_pos.x, pixel_pos.y - scroll_y);
    vec2 ndc = vec2(
        (screen_pos.x / viewport_size.x) * 2.0 - 1.0,
        1.0 - (screen_pos.y / viewport_size.y) * 2.0
    );
    gl_Position = vec4(ndc, 0.0, 1.0);
    v_color = card.color;
}