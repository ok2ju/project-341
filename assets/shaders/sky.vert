#version 410 core

// One triangle over the whole view, at the depth of the far plane. It needs no vertex buffer.

uniform mat4 clipToWorld; // of a camera at the origin, so a place is also a direction

out vec3 direction; // in the axes of the world, not normalized

void main() {
    vec2 corner = vec2(gl_VertexID == 1 ? 3.0 : -1.0, gl_VertexID == 2 ? 3.0 : -1.0);
    // The place on the near plane: the numbers of the far plane are less exact.
    direction = (clipToWorld * vec4(corner, -1.0, 1.0)).xyz;
    gl_Position = vec4(corner, 1.0, 1.0);
}
