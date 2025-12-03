#version 450

layout(location = 0) in vec2 inPosition;   // 粒子中心位置
layout(location = 1) in vec2 inVelocity;   // 粒子速度
layout(location = 2) in vec4 inColor;      // 粒子颜色 (RGBA)

layout(location = 0) out vec4 vsColor;     // 传给几何着色器
layout(location = 1) out vec2 vsVelocity;  // 粒子速度信息

void main() {
    gl_Position = vec4(inPosition, 0.0, 1.0); // z = 0
    vsColor = inColor;
    vsVelocity = inVelocity;
}

