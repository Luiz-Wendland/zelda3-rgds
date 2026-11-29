#version 300 es

/*
  zelda3 passthrough - top screen blit when the CRT filter is off.
  Same shape as zfast_crt.glsl: the engine skips the #version line and
  prepends #define VERTEX / #define FRAGMENT to the rest of the file.
*/

#if defined(VERTEX)
uniform mat4 MVPMatrix;
in vec4 VertexCoord;
in vec4 TexCoord;
out vec2 vTex;
void main() {
  gl_Position = MVPMatrix * VertexCoord;
  vTex = TexCoord.xy;
}
#elif defined(FRAGMENT)
precision mediump float;
uniform sampler2D Texture;
in vec2 vTex;
out vec4 FragColor;
void main() {
  FragColor = texture(Texture, vTex);
}
#endif
