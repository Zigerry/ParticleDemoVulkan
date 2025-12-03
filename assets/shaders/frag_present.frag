#version 450

layout(location = 0) in vec4 gsColor;
layout(location = 1) in vec2 gsVelocity; // 添加这个声明以避免验证警告

layout(location = 0) out vec4 outColor; // 只输出颜色附件

void main() {
    // 只输出颜色信息，不输出velocity
    outColor = gsColor;
}