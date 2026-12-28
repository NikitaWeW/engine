#version 460
#extension GL_EXT_scalar_block_layout : require
#extension GL_EXT_buffer_reference : require

struct InstanceData {
    vec2 pos;
    vec2 size;
    vec4 color;
    int textureIndex;
    float radiusTL, radiusTR; // Corner rounding
    float radiusBL, radiusBR; //
    float borderL, borderR; // Border widths
    float borderT, borderB; //
};
layout(buffer_reference, scalar) readonly buffer InstanceDataArray {
    InstanceData data[];
};

layout(push_constant) uniform PushConstants {
    InstanceDataArray instanceData;
}
pushConstants;

#pragma stage vertex

const vec2 uvs[4] = vec2[](
    vec2(0.0f, 0.0f), 
    vec2(1.0f, 0.0f), 
    vec2(1.0f, 1.0f),
    vec2(0.0f, 1.0f) 
);

layout(location = 0) out VsOut {
    vec2 uv;
    flat uint instanceID;
}
vs_out;

void main() {
    InstanceData instance = pushConstants.instanceData.data[gl_InstanceIndex];
    vs_out.instanceID = gl_InstanceIndex;
    vs_out.uv = uvs[gl_VertexIndex];

    gl_Position = vec4(instance.pos + vs_out.uv * instance.size, 0, 1);
}

#pragma stage fragment

layout(location = 0) in VsOut {
    vec2 uv;
    flat uint instanceID;
}
fs_in;

layout(set = 0, binding = 0) uniform sampler2D uTextures[];

layout(location = 0) out vec4 oFrag;

#extension GL_EXT_nonuniform_qualifier : require

vec4 texture(uint index, vec2 uv) {
    return texture(uTextures[index], uv);
}

void main() {
    InstanceData instance = pushConstants.instanceData.data[fs_in.instanceID];

    // Pixel coordinates in pixel space
    // Local position inside the rectangle (0..instance.size.x, 0..instance.size.y)
    vec2 local = instance.pos * fs_in.uv;
    // Original corner radii
    float tl = instance.radiusTL;
    float bl = instance.radiusTL;
    float tr = instance.radiusTL;
    float br = instance.radiusTL;
    // Border thicknesses

    bool CLAY_BORDERS_ARE_INSET = true; // it is true
    bool isBorder = (instance.borderL > 0.0 || instance.borderR > 0.0 || instance.borderT > 0.0 || instance.borderB > 0.0);
    float outerAlpha = 1.0;
    // If it is not a border but rect or image, then it only has outer border what is provided
    // Otherwise it increases the outer border, but the provided border is the inner border
    // I think is better not increase rounding radius when that radius is smaller than border thickness
    float outer_tl;
    float outer_tr;
    float outer_bl;
    float outer_br;
    // if (CLAY_BORDERS_ARE_INSET) {
    outer_tl = tl;
    outer_tr = tr;
    outer_bl = bl;
    outer_br = br;
    tl = (tl > min(instance.borderT, instance.borderL)) ? tl - min(instance.borderT, instance.borderL) : tl;
    tr = (tr > min(instance.borderT, instance.borderR)) ? tr - min(instance.borderT, instance.borderR) : tr;
    bl = (bl > min(instance.borderB, instance.borderL)) ? bl - min(instance.borderB, instance.borderL) : bl;
    br = (br > min(instance.borderB, instance.borderR)) ? br - min(instance.borderB, instance.borderR) : br;
    // } else {
    //     outer_tl = (tl > min(T, L)) ? tl + min(T, L) : tl;
    //     outer_tr = (tr > min(T, R)) ? tr + min(T, R) : tr;
    //     outer_bl = (bl > min(B, L)) ? bl + min(B, L) : bl;
    //     outer_br = (br > min(B, R)) ? br + min(B, R) : br;
    // }
    if(outer_tl > 0.0 && local.x < outer_tl && local.y < outer_tl)
        outerAlpha = step(length(local - vec2(outer_tl, outer_tl)), outer_tl);
    if(outer_tr > 0.0 && local.x > instance.size.x -  outer_tr && local.y < outer_tr)
        outerAlpha *= step(length(local - vec2(instance.size.x -  outer_tr, outer_tr)), outer_tr);
    if(outer_bl > 0.0 && local.x < outer_bl && local.y > instance.size.y - outer_bl)
        outerAlpha *= step(length(local - vec2(outer_bl, instance.size.y - outer_bl)), outer_bl);
    if(outer_br > 0.0 && local.x > instance.size.x -  outer_br && local.y > instance.size.y - outer_br)
        outerAlpha *= step(length(local - vec2(instance.size.x -  outer_br, instance.size.y - outer_br)), outer_br);
    if(outerAlpha < 0.5)
        discard;
    // -------- Border logic --------
    if(isBorder) {
        float iw = instance.size.x - instance.borderL - instance.borderR;
        float ih = instance.size.y - instance.borderT - instance.borderB;
        vec2 innerLocal = local - vec2(instance.borderL, instance.borderT);
        // Check if pixel is inside inner rounded rect
        bool insideInner = true;
        if(tl > 0.0 && innerLocal.x < tl && innerLocal.y < tl)
            insideInner = (length(innerLocal - vec2(tl, tl)) <= tl);
        if(tr > 0.0 && innerLocal.x > iw - tr && innerLocal.y < tr)
            insideInner = insideInner && (length(innerLocal - vec2(iw - tr, tr)) <= tr);
        // Bottom-left
        if(bl > 0.0 && innerLocal.x < bl && innerLocal.y > ih - bl)
            insideInner = insideInner && (length(innerLocal - vec2(bl, ih - bl)) <= bl);
        // Bottom-right
        if(br > 0.0 && innerLocal.x > iw - br && innerLocal.y > ih - br)
            insideInner = insideInner && (length(innerLocal - vec2(iw - br, ih - br)) <= br);
        // Discard pixels inside inner rounded rect
        if(insideInner && innerLocal.x >= 0.0 && innerLocal.x <= iw && innerLocal.y >= 0.0 && innerLocal.y <= ih)
            discard;
        oFrag = instance.color;
    } else {
        // -------- Non-border rectangle or image --------
        if(instance.textureIndex == -1) {
            oFrag = instance.color;
        } else {
            oFrag = texture(instance.textureIndex, fs_in.uv);
        }
    }
}
