#pragma once

inline const char* VS_BLACKHOLE = R"GLSL(
#version 330 core
out vec2 vUV;
void main() {
    vec2 pos[3] = vec2[3](vec2(-1.0, -1.0), vec2(3.0, -1.0), vec2(-1.0, 3.0));
    gl_Position = vec4(pos[gl_VertexID], 0.0, 1.0);
    vUV = pos[gl_VertexID] * 0.5 + 0.5;
}
)GLSL";

inline const char* FS_BLACKHOLE = R"GLSL(
#version 330 core
in vec2 vUV;
out vec4 FragColor;
uniform vec2 uResolution;
uniform float uTime, uDist;
uniform mat4 uInvViewProj, uViewProj;
uniform vec3 uCamWorldPos;

float hash12(vec2 p) { vec3 p3 = fract(vec3(p.xyx)*0.1031); p3 += dot(p3, p3.yzx+33.33); return fract((p3.x+p3.y)*p3.z); }
float hash13(vec3 p3) { p3 = fract(p3*0.1031); p3 += dot(p3, p3.zyx+31.32); return fract((p3.x+p3.y)*p3.z); }
float vnoise2(vec2 p) {
    vec2 i = floor(p), f = fract(p), u = f*f*(3.0-2.0*f);
    return mix(mix(hash12(i), hash12(i+vec2(1,0)), u.x), mix(hash12(i+vec2(0,1)), hash12(i+vec2(1,1)), u.x), u.y);
}
float vnoise3(vec3 p) {
    vec3 i = floor(p), f = fract(p), u = f*f*(3.0-2.0*f);
    float n000=hash13(i), n100=hash13(i+vec3(1,0,0)), n010=hash13(i+vec3(0,1,0)), n110=hash13(i+vec3(1,1,0));
    float n001=hash13(i+vec3(0,0,1)), n101=hash13(i+vec3(1,0,1)), n011=hash13(i+vec3(0,1,1)), n111=hash13(i+vec3(1,1,1));
    return mix(mix(mix(n000,n100,u.x), mix(n010,n110,u.x), u.y), mix(mix(n001,n101,u.x), mix(n011,n111,u.x), u.y), u.z);
}
float fbm2(vec2 p) { float v=0.0,a=0.5; mat2 rot=mat2(0.8,0.6,-0.6,0.8); for(int i=0;i<4;++i){ v+=a*vnoise2(p); p=rot*p*2.03; a*=0.5; } return v; }
float fbm3(vec3 p) { float v=0.0,a=0.5; for(int i=0;i<4;++i){ v+=a*vnoise3(p); p=p*2.04+vec3(1.7,9.2,3.4); a*=0.5; } return v; }

vec3 sampleCosmos(vec3 dir, float time) {
    vec3 d = normalize(dir);
    vec3 col = vec3(0.008, 0.011, 0.022);
    vec3 galAxis = normalize(vec3(0.35, 0.82, 0.45));
    float band = exp(-abs(dot(d, galAxis)) * 4.2);
    float neb1 = fbm3(d * 3.2 + vec3(0.0, 0.0, time * 0.003));
    float neb2 = fbm3(d * 6.5 + vec3(4.2, 1.7, 2.9));
    float dust = smoothstep(0.38, 0.72, fbm3(d * 5.0 + vec3(1.3, 8.1, 0.5)));
    vec3 nebCol = vec3(0.05,0.14,0.30)*smoothstep(0.25,0.80,neb1) + vec3(0.24,0.06,0.22)*smoothstep(0.40,0.88,neb2) + vec3(0.32,0.14,0.06)*band*smoothstep(0.45,0.85,neb1);
    col += nebCol * (0.45 + 0.85 * band) * (1.0 - 0.55 * dust * band);

    for (int layer = 0; layer < 3; ++layer) {
        float scale = (layer==0)?140.0:((layer==1)?260.0:420.0);
        vec3 p = d * scale, id = floor(p), f = fract(p) - 0.5;
        float h = hash13(id + float(layer)*19.3), thresh = (layer==0)?0.972:((layer==1)?0.960:0.945);
        if (h > thresh) {
            vec3 off = vec3(hash13(id+1.1), hash13(id+2.3), hash13(id+3.7)) - 0.5;
            float star = pow(smoothstep((layer==0)?0.16:0.12, 0.0, length(f - off*0.55)), 2.2);
            float temp = hash13(id + 7.9);
            vec3 sCol = mix(vec3(1.0,0.68,0.45), vec3(0.65,0.82,1.0), temp);
            if (temp > 0.88) sCol = vec3(0.75,0.90,1.0)*1.4;
            col += sCol * star * (0.85 + 0.15*sin(time*(1.5+h*4.0)+h*50.0)) * ((layer==0)?1.8:0.9);
        }
    }

    // Distant Tilted Spiral Galaxy
    {
        vec3 galCenterDir = normalize(vec3(-0.74, 0.44, -0.51));
        vec3 gRight = normalize(cross(vec3(0,1,0), galCenterDir)), gUp = cross(galCenterDir, gRight);
        if (dot(d, galCenterDir) > 0.85) {
            vec2 gp = vec2(dot(d, gRight), dot(d, gUp));
            float ca = cos(0.45), sa = sin(0.45); gp = mat2(ca,-sa,sa,ca)*gp; gp.y *= 2.4;
            float r = length(gp);
            if (r < 0.22) {
                float arm = sin(atan(gp.y, gp.x)*2.0 - r*38.0 + fbm2(gp*35.0)*1.6);
                col += vec3(1.0,0.86,0.65)*exp(-r*r*550.0)*1.35 + vec3(0.48,0.72,1.0)*smoothstep(-0.2,0.85,arm)*exp(-r*16.0)*0.55;
            }
        }
    }

    // Distant Pulsar with twin relativistic jets
    {
        vec3 pDir = normalize(vec3(0.54, 0.50, -0.68));
        if (dot(d, pDir) > 0.96) {
            vec3 pRight = normalize(cross(vec3(0,1,0), pDir)), pUp = cross(pDir, pRight);
            vec2 pp = vec2(dot(d, pRight), dot(d, pUp));
            float r = length(pp), pulse = 0.65 + 0.35*sin(time*7.5), jAng = 0.55 + sin(time*1.8)*0.12;
            vec2 jDir = vec2(cos(jAng), sin(jAng));
            float along = dot(pp, jDir), perp = abs(dot(pp, vec2(-jDir.y, jDir.x)));
            float jet = exp(-perp*420.0)*exp(-abs(along)*24.0)*smoothstep(0.002,0.015,abs(along));
            col += vec3(0.65,0.88,1.0)*(exp(-r*190.0)*2.2*pulse + jet*1.4*pulse);
        }
    }
    return col;
}

void main() {
    vec4 worldFar = uInvViewProj * vec4(vUV*2.0-1.0, 1.0, 1.0); worldFar /= worldFar.w;
    vec3 rayDir = normalize(worldFar.xyz - uCamWorldPos);
    float tilt = 0.30, c = cos(tilt), s = sin(tilt);
    vec3 diskX = vec3(1,0,0), diskY = vec3(0,c,s), diskZ = vec3(0,-s,c);
    mat3 diskRot = mat3(diskX, diskY, diskZ);
    vec3 rel = uCamWorldPos - vec3(0.0, 0.0, -uDist);
    vec3 pos = vec3(dot(rel,diskX), dot(rel,diskY), dot(rel,diskZ));
    vec3 rd  = normalize(vec3(dot(rayDir,diskX), dot(rayDir,diskY), dot(rayDir,diskZ)));
    float rs = 1.0, rISCO = 1.75, rOuter = 9.2, transmittance = 1.0;
    vec3 accumGlow = vec3(0.0);
    bool hitHorizon = false;
    // The black-hole background is raymarched, so explicitly write the depth
    // of its first visible disk / photon-sphere / horizon event. This lets real
    // 3D planets behind it be occluded by the black hole instead of painting
    // over the fullscreen background pass.
    vec3 depthPos = vec3(0.0);
    bool hasDepthHit = false;
    for (int i=0; i<96; ++i) {
        float r = length(pos);
        if (r < rs*1.02) {
            hitHorizon = true;
            if (!hasDepthHit) { depthPos = pos; hasDepthHit = true; }
            break;
        }
        if (!hasDepthHit && r < 1.80) {
            depthPos = pos;
            hasDepthHit = true;
        }
        if (r > 48.0 && dot(pos, rd) > 0.0) break;
        float stepSize = clamp(r*0.085, 0.035, 0.65);
        if (abs(pos.y) < 0.8 && r < rOuter+1.5) stepSize = min(stepSize, max(0.025, abs(pos.y)*0.45+0.025));
        vec3 L = cross(pos, rd);
        vec3 nextPos = pos + rd*stepSize;
        vec3 nextRd  = normalize(rd - 1.55*rs*dot(L,L)*pos/pow(max(r,0.1),5.0)*stepSize);
        if ((pos.y > 0.0 && nextPos.y <= 0.0) || (pos.y < 0.0 && nextPos.y >= 0.0)) {
            vec3 hitP = mix(pos, nextPos, abs(pos.y)/(abs(pos.y)+abs(nextPos.y)+1e-6));
            float rad = length(hitP.xz);
            if (rad > rISCO && rad < rOuter) {
                if (!hasDepthHit) { depthPos = hitP; hasDepthHit = true; }
                float u = (rad-rISCO)/(rOuter-rISCO), swirl = atan(hitP.z, hitP.x) + uTime*(2.6/pow(rad,1.35))*0.85;
                float n1 = fbm2(vec2(rad*2.2, swirl*2.0)), n2 = fbm2(vec2(rad*5.0-uTime*0.3, swirl*4.0));
                float density = smoothstep(0.0,0.08,u)*smoothstep(1.0,0.25,u)*(0.45+0.55*(sin(swirl*3.0-rad*2.6+n1*3.0)*0.5+0.5))*(0.55+0.45*n2);
                vec3 diskCol = mix(mix(vec3(0.85,0.92,1.0), vec3(1.0,0.62,0.18), smoothstep(0.0,0.28,u)), vec3(0.65,0.14,0.05), smoothstep(0.28,0.95,u));
                float doppler = dot(normalize(vec3(-hitP.z,0.0,hitP.x)), -rd);
                diskCol *= pow(clamp(1.0+doppler*0.45, 0.35, 1.85), 2.0);
                diskCol = mix(diskCol, diskCol*vec3(0.82,0.92,1.15), clamp(doppler,0.0,1.0)*0.5);
                float alpha = clamp(density*1.15, 0.0, 0.95);
                accumGlow += transmittance*diskCol*(1.55+(1.0-u)*1.4)*alpha;
                transmittance *= (1.0 - alpha*0.82);
            }
        }
        accumGlow += transmittance*vec3(1.0,0.72,0.38)*exp(-abs(r-1.52)*5.2)*0.028*stepSize;
        pos = nextPos; rd = nextRd;
        if (transmittance < 0.02) break;
    }
    vec3 bg = hitHorizon ? vec3(0.0) : sampleCosmos(normalize(diskRot*rd), uTime);
    vec3 color = accumGlow + transmittance*bg;
    color = (color*(2.51*color+0.03))/(color*(2.43*color+0.59)+0.14);
    FragColor = vec4(pow(clamp(color,0.0,1.0), vec3(1.0/2.2)), 1.0);

    if (hasDepthHit) {
        vec3 hitWorld = vec3(0.0, 0.0, -uDist) + diskRot * depthPos;
        vec4 hitClip = uViewProj * vec4(hitWorld, 1.0);
        gl_FragDepth = clamp((hitClip.z / hitClip.w) * 0.5 + 0.5, 0.0, 1.0);
    } else {
        // Clear-sky pixels stay at the far plane so foreground planets remain visible.
        gl_FragDepth = 1.0;
    }
}
)GLSL";

inline const char* VS_SCENE = R"GLSL(
#version 330 core
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec3 aColor;
layout(location = 3) in vec2 aUV;
layout(location = 4) in float aMatType;
uniform mat4 uModel, uViewProj;
out vec3 vWorldPos, vLocalPos, vNormal, vColor; out vec2 vUV; out float vMatType;
void main() {
    vec4 wp = uModel * vec4(aPos, 1.0);
    vWorldPos = wp.xyz; vLocalPos = aPos;
    vNormal = mat3(transpose(inverse(uModel))) * aNormal;
    vColor = aColor; vUV = aUV; vMatType = aMatType;
    gl_Position = uViewProj * wp;
}
)GLSL";

inline const char* FS_SCENE = R"GLSL(
#version 330 core
in vec3 vWorldPos, vLocalPos, vNormal, vColor; in vec2 vUV; in float vMatType;
uniform vec3 uCamPos, uPlanetColor, uPlanetCenter;
uniform float uTime, uDist, uMatOverride, uPlanetRadius;
out vec4 FragColor;

float hash12(vec2 p) { vec3 p3=fract(vec3(p.xyx)*0.1031); p3+=dot(p3,p3.yzx+33.33); return fract((p3.x+p3.y)*p3.z); }
float hash13(vec3 p3) { p3=fract(p3*0.1031); p3+=dot(p3,p3.zyx+31.32); return fract((p3.x+p3.y)*p3.z); }
float vnoise2(vec2 p) {
    vec2 i=floor(p), f=fract(p), u=f*f*(3.0-2.0*f);
    return mix(mix(hash12(i),hash12(i+vec2(1,0)),u.x), mix(hash12(i+vec2(0,1)),hash12(i+vec2(1,1)),u.x), u.y);
}
float vnoise3(vec3 p) {
    vec3 i=floor(p), f=fract(p), u=f*f*(3.0-2.0*f);
    float n000=hash13(i), n100=hash13(i+vec3(1,0,0)), n010=hash13(i+vec3(0,1,0)), n110=hash13(i+vec3(1,1,0));
    float n001=hash13(i+vec3(0,0,1)), n101=hash13(i+vec3(1,0,1)), n011=hash13(i+vec3(0,1,1)), n111=hash13(i+vec3(1,1,1));
    return mix(mix(mix(n000,n100,u.x), mix(n010,n110,u.x), u.y), mix(mix(n001,n101,u.x), mix(n011,n111,u.x), u.y), u.z);
}
float fbm3(vec3 p) { float v=0.0,a=0.5; for(int i=0;i<5;++i){ v+=a*vnoise3(p); p=p*2.04+vec3(1.7,9.2,3.4); a*=0.5; } return v; }

vec3 perturbNormal(vec3 N, vec3 p, float scale, float strength) {
    float e = 0.015;
    float h0 = fbm3(p * scale);
    float hx = fbm3((p + vec3(e,0,0)) * scale) - h0;
    float hy = fbm3((p + vec3(0,e,0)) * scale) - h0;
    float hz = fbm3((p + vec3(0,0,e)) * scale) - h0;
    return normalize(N - vec3(hx, hy, hz) * (strength / e));
}

vec3 renderTelemetryScreen(int id, vec2 uv, float t, float dist) {
    vec3 bg = vec3(0.02,0.05,0.08) + vec3(0.02,0.08,0.12)*clamp(step(0.95,fract(uv.x*8.0))+step(0.95,fract(uv.y*6.0)),0.0,1.0);
    if (id==3) {
        vec2 p = uv*2.0-1.0; float r = length(p);
        float ring = smoothstep(0.03,0.0,abs(r-0.35))+smoothstep(0.03,0.0,abs(r-0.68));
        float beam = pow(max(0.0,cos(atan(p.y,p.x)+t*2.2)),12.0)*smoothstep(0.9,0.1,r);
        return bg + vec3(0.15,0.78,1.0)*(ring*0.6+beam*0.5) + vec3(1.0,0.5,0.15)*smoothstep(0.18,0.12,r);
    } else if (id==4) {
        return bg + vec3(0.1,0.95,0.65)*smoothstep(0.04,0.0,abs(uv.y-(sin(uv.x*16.0-t*4.5)*0.22+0.5))) + vec3(1.0,0.6,0.2)*smoothstep(0.03,0.0,abs(uv.y-(cos(uv.x*26.0+t*6.0)*0.12+0.5)));
    } else if (id==5) {
        float bar = floor(uv.y*6.0), fill = fract(sin(bar*12.7+floor(t*1.5))*43758.5453);
        float isLit = step(uv.x, 0.2+0.75*fill)*step(0.25, fract(uv.y*6.0));
        return bg + ((bar>4.0)?vec3(1.0,0.3,0.2):vec3(0.2,0.85,1.0))*isLit*0.85;
    } else if (id==6) {
        float curve = 0.2+0.6*pow(uv.x,1.8)+0.05*sin(uv.x*10.0-t*2.0);
        return bg + vec3(0.25,0.85,1.0)*smoothstep(0.04,0.0,abs(uv.y-curve)) + vec3(1.0,0.85,0.3)*smoothstep(0.06,0.02,length(uv-vec2(fract(t*0.12),curve)));
    } else {
        return bg + vec3(0.3,0.7,1.0)*smoothstep(0.04,0.0,abs(length(uv-0.5)-0.32)) + vec3(0.15,0.9,0.8)*(0.5+0.5*sin(t*5.0+uv.x*8.0))*0.25;
    }
}

void main() {
    vec3 N = normalize(vNormal), V = normalize(uCamPos - vWorldPos);
    int mat = (uMatOverride >= 0.0) ? int(uMatOverride + 0.5) : int(vMatType + 0.5);

    if (mat == 1) {
        float fresnel = pow(1.0 - max(dot(N, V), 0.0), 3.0);
        FragColor = vec4(mix(vec3(0.04,0.12,0.18), vec3(0.22,0.48,0.68), fresnel), 0.07 + fresnel*0.28);
        return;
    }
    if (mat == 2) { FragColor = vec4(vColor*1.45*(0.88+0.12*sin(uTime*3.0+vWorldPos.z*2.0)), 1.0); return; }
    if (mat >= 3 && mat <= 7) { FragColor = vec4(renderTelemetryScreen(mat, vUV, uTime, uDist)*1.25, 1.0); return; }
    if (mat == 8) {
        vec3 albedo = vColor*(0.55 + 0.65*(vnoise2(vUV*12.0)*0.6+vnoise2(vUV*28.0)*0.4));
        float ndlBH = max(dot(N, normalize(vec3(0.0,0.4,-uDist)-vWorldPos)), 0.0);
        float ndlStar = max(dot(N, normalize(vec3(0.6,0.7,0.4))), 0.0);
        FragColor = vec4(albedo*(0.06 + ndlBH*1.35*vec3(1.0,0.66,0.34) + ndlStar*0.55*vec3(0.65,0.80,1.0)), 1.0);
        return;
    }

    vec3 starLightDir = normalize(vec3(0.75, 0.48, 0.45));
    vec3 bhLightDir = normalize(vec3(0.0, 0.0, -uDist) - vWorldPos);

    // mat 9: 3D Ringed Gas Giant "Aurelia"
    if (mat == 9) {
        vec3 lp = normalize(vLocalPos);
        float swirl = fbm3(lp * 4.5);
        float band = sin((lp.y * 1.15 + swirl * 0.25) * 18.0) * 0.5 + 0.5;
        vec3 albedo = mix(vec3(0.55,0.32,0.18), mix(vec3(0.88,0.70,0.44), vec3(0.96,0.88,0.72), swirl), band);
        float storm = length(lp - normalize(vec3(0.5, -0.22, 0.82)));
        albedo = mix(vec3(0.88,0.34,0.16), albedo, smoothstep(0.10, 0.26, storm));
        vec3 pN = perturbNormal(N, lp, 6.0, 0.08);
        float ndlS = smoothstep(-0.08, 0.85, dot(pN, starLightDir));
        float ndlB = max(dot(pN, bhLightDir), 0.0);
        float rim = pow(1.0 - max(dot(N, V), 0.0), 3.2);
        vec3 col = albedo*(0.03 + ndlS*1.25) + albedo*vec3(1.0,0.62,0.28)*ndlB*0.48 + vec3(0.95,0.78,0.52)*rim*(0.2 + 0.6*ndlS);
        FragColor = vec4(col, 1.0);
        return;
    }

    // mat 10: 3D Planetary Ring with Cassini Gap & Real 3D Planet Shadow
    if (mat == 10) {
        float u = vUV.x;
        float fine = sin(u * 65.0) * 0.5 + 0.5;
        float med  = sin(u * 18.0 + 1.2) * 0.5 + 0.5;
        float cassini = smoothstep(0.03, 0.07, abs(u - 0.52));
        float alpha = (0.35 + 0.45*fine) * (0.65 + 0.35*med) * cassini * smoothstep(0.0,0.08,u) * smoothstep(1.0,0.90,u);
        // Ray-sphere shadow from parent planet
        vec3 oc = vWorldPos - uPlanetCenter;
        float b = dot(oc, starLightDir), c = dot(oc, oc) - uPlanetRadius*uPlanetRadius;
        float inShadow = (b < 0.0 && (b*b - c) > 0.0) ? 0.12 : 1.0;
        vec3 rAlb = mix(vec3(0.68,0.58,0.46), vec3(0.94,0.88,0.76), med);
        FragColor = vec4(rAlb * (0.10 + 1.05*inShadow), clamp(alpha*0.88, 0.0, 0.92));
        return;
    }

    // mat 11: 3D Oceanic Exoplanet "Thalassa" with 3D Relief, Ocean Specular & Clouds
    if (mat == 11) {
        vec3 lp = normalize(vLocalPos);
        float cont = fbm3(lp * 3.2);
        float isLand = smoothstep(0.49, 0.53, cont);
        float clouds = smoothstep(0.47, 0.78, fbm3(lp * 5.0 + vec3(uTime*0.02, 1.3, 0.0)));
        vec3 ocean = mix(vec3(0.03,0.14,0.38), vec3(0.06,0.30,0.54), smoothstep(0.30, 0.49, cont));
        vec3 land  = mix(vec3(0.14,0.38,0.18), vec3(0.58,0.50,0.34), smoothstep(0.53, 0.78, cont));
        vec3 surf  = mix(ocean, land, isLand);
        surf = mix(surf, vec3(0.90,0.95,1.0), smoothstep(0.75, 0.90, abs(lp.y) + cont*0.08));
        vec3 pN = mix(N, perturbNormal(N, lp, 8.0, 0.28), isLand);
        float ndlS = smoothstep(-0.08, 0.90, dot(pN, starLightDir));
        float ndlB = max(dot(pN, bhLightDir), 0.0);
        float specOcean = pow(max(dot(N, normalize(starLightDir + V)), 0.0), 48.0) * (1.0 - isLand) * (1.0 - clouds);
        surf = mix(surf, vec3(0.96,0.98,1.0), clouds * 0.80);
        float night = smoothstep(0.15, -0.10, dot(N, starLightDir));
        float cities = isLand * step(0.74, vnoise3(lp * 28.0)) * night * (1.0 - clouds);
        float rim = pow(1.0 - max(dot(N, V), 0.0), 3.0);
        vec3 col = surf*(0.03 + ndlS*1.25) + surf*vec3(1.0,0.58,0.25)*ndlB*0.35 + vec3(1.0,0.92,0.8)*specOcean*0.75 + vec3(0.28,0.68,1.0)*rim*(0.3+0.7*ndlS) + vec3(1.0,0.76,0.35)*cities*0.75;
        FragColor = vec4(col, 1.0);
        return;
    }

    // mat 12: 3D Cratered Rocky Moon
    if (mat == 12) {
        vec3 lp = normalize(vLocalPos);
        vec3 pN = perturbNormal(N, lp, 10.0, 0.35);
        float cr = fbm3(lp * 7.5);
        vec3 alb = mix(vec3(0.36,0.37,0.40), vec3(0.74,0.72,0.68), cr);
        float ndlS = smoothstep(-0.06, 0.90, dot(pN, starLightDir));
        float ndlB = max(dot(pN, bhLightDir), 0.0);
        FragColor = vec4(alb*(0.04 + ndlS*1.2) + alb*vec3(1.0,0.6,0.28)*ndlB*0.35, 1.0);
        return;
    }

    // mat 13: 3D Tidally Heated Volcanic Planet "Pyros"
    if (mat == 13) {
        vec3 lp = normalize(vLocalPos);
        float crack = 1.0 - abs(fbm3(lp * 5.5 + vec3(0, uTime*0.015, 0))*2.0 - 1.0);
        float lava = pow(smoothstep(0.64, 0.98, crack), 2.4);
        vec3 pN = perturbNormal(N, lp, 9.0, 0.30);
        float ndlB = max(dot(pN, bhLightDir), 0.0);
        float rim = pow(1.0 - max(dot(N, V), 0.0), 3.0);
        vec3 col = vec3(0.10,0.08,0.09)*(0.10 + ndlB*1.45)*vec3(1.0,0.68,0.42) + mix(vec3(1.0,0.22,0.02), vec3(1.0,0.88,0.28), lava)*lava*2.0 + vec3(1.0,0.35,0.10)*rim*0.5;
        FragColor = vec4(col, 1.0);
        return;
    }

    // mat 14: 3D Ice Giant "Boreas" & Dwarf Planet "Kaelen"
    if (mat == 14) {
        vec3 lp = normalize(vLocalPos);
        float wisp = fbm3(lp * 4.5);
        float band = sin((lp.y + wisp*0.2)*14.0)*0.5 + 0.5;
        vec3 alb = uPlanetColor * (0.65 + 0.55*(band*0.6 + wisp*0.4));
        vec3 pN = perturbNormal(N, lp, 6.0, 0.15);
        float ndlS = smoothstep(-0.08, 0.90, dot(pN, starLightDir));
        float ndlB = max(dot(pN, bhLightDir), 0.0);
        float rim = pow(1.0 - max(dot(N, V), 0.0), 3.0);
        FragColor = vec4(alb*(0.05 + ndlS*1.15) + alb*vec3(1.0,0.6,0.3)*ndlB*0.35 + uPlanetColor*rim*0.8, 1.0);
        return;
    }

    // mat 16: tiny procedural ocean world inside the bridge hologram.
    if (mat == 16) {
        vec3 lp = normalize(vLocalPos);
        float continent = fbm3(lp * 3.6 + vec3(1.7, 2.4, 0.8));
        float detail = fbm3(lp * 13.0 + vec3(4.1, 0.7, 2.3));
        float landMask = smoothstep(0.465, 0.535, continent + (detail - 0.5) * 0.12);
        float desertMask = smoothstep(0.58, 0.76, fbm3(lp * 5.5 + vec3(7.0, 1.0, 3.0)));
        vec3 ocean = mix(vec3(0.012, 0.075, 0.22), vec3(0.025, 0.24, 0.48), smoothstep(0.25, 0.72, detail));
        vec3 land = mix(vec3(0.075, 0.27, 0.16), vec3(0.56, 0.39, 0.20), desertMask);
        vec3 surface = mix(ocean, land, landMask);
        float polar = smoothstep(0.78, 0.96, abs(lp.y) + continent * 0.08);
        surface = mix(surface, vec3(0.76, 0.86, 0.91), polar * 0.82);
        float cloudField = fbm3(lp * 10.0 + vec3(uTime * 0.025, 1.9, -uTime * 0.012));
        float cloud = smoothstep(0.59, 0.76, cloudField) * (0.72 + 0.28 * fbm3(lp * 23.0));
        vec3 pN = perturbNormal(N, lp, 11.0, 0.10);
        float day = max(dot(pN, starLightDir), 0.0);
        float bhFill = max(dot(pN, bhLightDir), 0.0);
        float oceanSpec = pow(max(dot(N, normalize(starLightDir + V)), 0.0), 42.0) * (1.0 - landMask);
        float night = 1.0 - smoothstep(-0.18, 0.18, dot(N, starLightDir));
        float cityLights = landMask * step(0.76, vnoise3(lp * 34.0)) * night;
        float rim = pow(1.0 - max(dot(N, V), 0.0), 3.0);
        vec3 color = surface * (0.055 + day * 1.28)
                   + surface * vec3(0.18, 0.42, 0.78) * bhFill * 0.32
                   + vec3(0.78, 0.90, 1.0) * oceanSpec * 0.55
                   + vec3(0.80, 0.88, 1.0) * cloud * (0.10 + day * 0.72)
                   + vec3(1.0, 0.62, 0.28) * cityLights * 0.48
                   + vec3(0.08, 0.42, 1.0) * rim * 0.42;
        FragColor = vec4(color, 1.0);
        return;
    }
    // mat 17: thin blue atmosphere, retained only on the planetary limb.
    if (mat == 17) {
        float ndv = max(dot(N, V), 0.0);
        float limb = pow(1.0 - ndv, 2.25);
        if (limb < 0.045) discard;
        float sunSide = 0.22 + 0.78 * max(dot(N, starLightDir), 0.0);
        vec3 glow = vec3(0.12, 0.56, 1.0) * limb * sunSide * 2.1;
        FragColor = vec4(glow, 1.0);
        return;
    }
    // mat 15: 3D Atmospheric Scattering Shell (outer glowing limb)
    if (mat == 15) {
        float ndv = max(dot(N, V), 0.0);
        float limb = pow(1.0 - ndv, 3.2) * smoothstep(0.0, 0.35, ndv);
        float sunSide = 0.25 + 0.75 * max(dot(N, starLightDir), 0.0);
        FragColor = vec4(uPlanetColor * 1.4, clamp(limb * sunSide * 0.75, 0.0, 0.85));
        return;
    }

    // Bridge Interior & Exterior Hull (mat == 0)
    vec3 albedo = vColor * (0.92 + 0.14*vnoise2(vWorldPos.xz*6.0+vWorldPos.y*3.0));
    vec3 lDiskDir = normalize(vec3(0.0,2.2,-12.0) - vWorldPos);
    float ndlDisk = max(dot(N, lDiskDir), 0.0), spec1 = pow(max(dot(N, normalize(lDiskDir+V)), 0.0), 32.0);
    vec3 lBridgeVec = vec3(0.0,2.3,0.5) - vWorldPos; float dBridge = length(lBridgeVec); vec3 lBridgeDir = lBridgeVec/max(dBridge,1e-4);
    float atten2 = 1.0/(1.0+0.09*dBridge*dBridge), ndlBridge = max(dot(N, lBridgeDir), 0.0), spec2 = pow(max(dot(N, normalize(lBridgeDir+V)), 0.0), 24.0);
    vec3 lRearVec = vec3(0.0,1.8,3.6) - vWorldPos; float dRear = length(lRearVec);
    float atten3 = 1.0/(1.0+0.18*dRear*dRear), ndlRear = max(dot(N, lRearVec/max(dRear,1e-4)), 0.0);
    float proxBoost = 1.0 + clamp((32.0-uDist)/28.0, 0.0, 1.0)*0.75;
    FragColor = vec4(albedo*0.16 + albedo*vec3(1.0,0.64,0.30)*ndlDisk*0.72*proxBoost + vec3(1.0,0.72,0.42)*spec1*0.35*proxBoost
                   + albedo*vec3(0.62,0.84,1.0)*ndlBridge*atten2*1.15 + vec3(0.7,0.9,1.0)*spec2*atten2*0.32 + albedo*vec3(1.0,0.78,0.55)*ndlRear*atten3*0.55, 1.0);
}
)GLSL";

inline const char* VS_HUD = R"GLSL(
#version 330 core
layout(location = 0) in vec2 aPos; layout(location = 1) in vec2 aUV; layout(location = 2) in vec4 aColor;
uniform vec2 uScreen; out vec2 vUV; out vec4 vColor;
void main() { vec2 ndc = (aPos/uScreen)*2.0-1.0; ndc.y = -ndc.y; gl_Position = vec4(ndc,0,1); vUV = aUV; vColor = aColor; }
)GLSL";

inline const char* FS_HUD = R"GLSL(
#version 330 core
in vec2 vUV; in vec4 vColor; uniform sampler2D uFontTex; uniform int uUseTex; out vec4 FragColor;
void main() { if (uUseTex==1) { float a=texture(uFontTex,vUV).r; if(a<0.1)discard; FragColor=vec4(vColor.rgb,vColor.a*a); } else FragColor=vColor; }
)GLSL";
