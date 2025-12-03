#version 450

layout(location = 0) in vec4 gsColor;
layout(location = 1) in vec2 gsVelocity; // 从几何着色器接收速度信息

layout(location = 0) out vec4 outColor; // 写入颜色附件
layout(location = 1) out vec2 outVelocity;

void main() {
    // 这里可以根据速度信息添加视觉效果，例如速度越快颜色越亮
    // 或者使用速度方向来调整颜色色调等
    
    // 简单地使用原始颜色，速度信息已可用
    outColor = gsColor;
    outVelocity = gsVelocity;
}