#version 450

layout(points) in;
layout(triangle_strip, max_vertices = 4) out;

layout(location = 0) in vec4 vsColor[];   // 顶点着色器输出
layout(location = 1) in vec2 vsVelocity[]; // 顶点着色器输出的速度信息

layout(location = 0) out vec4 gsColor;    // 输出给片段着色器
layout(location = 1) out vec2 gsVelocity; // 速度信息传递给片段着色器

void main() {
    vec4 center = gl_in[0].gl_Position;
    
    // 调整顶点顺序以确保正确形成四边形
    // 使用更明确的三角形带顺序：左下、右下、左上、右上
    // 考虑16:9宽高比，Y轴需要乘以(9/16)的比例因子使其在屏幕上看起来是正方形
    const float aspectRatioCompensation = 16.0 / 9.0;
    vec2 offsets[4] = vec2[](
        vec2(-0.5, -0.5 * aspectRatioCompensation), // 左下
        vec2( 0.5, -0.5 * aspectRatioCompensation), // 右下
        vec2(-0.5,  0.5 * aspectRatioCompensation), // 左上
        vec2( 0.5,  0.5 * aspectRatioCompensation)  // 右上
    );

    // 使用一个固定的比例因子来控制四边形大小
    // 这个值会直接在NDC空间中调整大小，无需屏幕尺寸信息
    const float sizeScale = 0.02; // 调整这个值来改变粒子大小

    for(int i = 0; i < 4; i++){
        // 直接使用固定比例因子计算NDC偏移
        vec2 ndcOffset = offsets[i] * sizeScale;
        // 使用明确的赋值方式避免可能的精度问题
        gl_Position = vec4(center.x + ndcOffset.x, center.y + ndcOffset.y, center.z, 1.0);
        gsColor = vsColor[0];
        gsVelocity = vsVelocity[0]; // 传递速度信息给片段着色器
        EmitVertex();
    }
    EndPrimitive();
}

