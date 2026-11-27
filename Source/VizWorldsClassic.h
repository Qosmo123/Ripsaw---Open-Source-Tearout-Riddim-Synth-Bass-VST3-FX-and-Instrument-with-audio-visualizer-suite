#pragma once
#include "VizCore.h"

//==============================================================================
// World 0: Goo (Refactored LiquidGL onto VizFeed + VizHost)
//   4 morphable materials: Mercury, Obsidian, Oil Slick, Molten
//   Damped-spring organic jelly physics, adaptive 4K raymarch + HDR bloom
//==============================================================================
class GooWorld : public VizWorld
{
public:
    bool create (VizGL& gl) override
    {
        const auto H = gl.head();
        pRay = gl.compile (H + R"(uniform sampler2D uAudio; uniform vec2 uResRender;
            uniform float uT, uGooT, uSub, uBass, uMid, uHigh, uLev, uHit, uKick, uSnare, uRise;
            uniform float uLfo1, uLfo2, uGate, uGlow, uDark, uYaw, uPitch, uDist, uMorph;
            uniform int uMatA, uMatB;

            float hash3(vec3 p){ p = fract(p * 0.3183099 + 0.1); p *= 17.0; return fract(p.x * p.y * p.z * (p.x + p.y + p.z)); }
            float noise3(vec3 x){
              vec3 i = floor(x), f = fract(x);
              f = f * f * f * (f * (f * 6.0 - 15.0) + 10.0);
              return mix(mix(mix(hash3(i), hash3(i + vec3(1,0,0)), f.x),
                             mix(hash3(i + vec3(0,1,0)), hash3(i + vec3(1,1,0)), f.x), f.y),
                         mix(mix(hash3(i + vec3(0,0,1)), hash3(i + vec3(1,0,1)), f.x),
                             mix(hash3(i + vec3(0,1,1)), hash3(i + vec3(1,1,1)), f.x), f.y), f.z);
            }
            float fbm3(vec3 p){
              float a = 0.5, s = 0.0;
              for (int i = 0; i < 3; i++){ s += a * noise3(p); p = p * 2.02 + vec3(11.3, 5.7, 3.1); a *= 0.5; }
              return s / 0.875;
            }
            mat2 rot(float a){ float c = cos(a), s = sin(a); return mat2(c, -s, s, c); }
            float smin(float a, float b, float k){ float h = clamp(0.5 + 0.5 * (b - a) / k, 0.0, 1.0); return mix(b, a, h) - k * h * (1.0 - h); }
            vec3 pal(float t){
              t = fract(t) * 4.0;
              vec3 c = mix(uP0, uP1, clamp(t, 0.0, 1.0));
              c = mix(c, uP2, clamp(t - 1.0, 0.0, 1.0));
              c = mix(c, uP3, clamp(t - 2.0, 0.0, 1.0));
              c = mix(c, uP0, clamp(t - 3.0, 0.0, 1.0));
              return c;
            }
            float spec(float x){ return texture(uAudio, vec2(clamp(x, 0.01, 0.99), 0.25)).r; }

            float map(vec3 p)
            {
              float t = uGooT;
              p.y -= 0.28 + 0.05 * sin(t * 0.7);
              p.xz = rot((0.22 * sin(t * 0.3) + 0.30 * uLfo1) * p.y) * p.xz;

              float st = clamp(0.12 * sin(t * 0.5) + 0.55 * uSub + 0.45 * uBass + 0.55 * uHit + 0.20 * uRise, -0.35, 1.35);
              vec3 q = p;
              q.y /= 1.0 + 0.5 * st;
              q.xz *= 1.0 + 0.25 * st;

              vec3 wq = q * 0.85;
              vec3 warp = vec3(noise3(wq + vec3(0.0, t * 0.23, 0.0)),
                               noise3(wq + vec3(5.2, -t * 0.19, 1.3)),
                               noise3(wq + vec3(2.1, 7.3, t * 0.21))) - 0.5;
              q += warp * (0.58 + 0.52 * uMid + 0.25 * uHit);

              float r = 0.62 + 0.18 * uBass + 0.12 * uSub + 0.10 * uHit + 0.08 * uRise;
              float d = length(q) - r;

              for (int i = 0; i < 3; i++)
              {
                float fi = float(i);
                float a = t * 0.28 + fi * 2.0944 + uLfo1 * 0.8;
                float reach = 0.42 + 0.20 * sin(t * 0.45 + fi * 2.1) + 0.38 * uMid + 0.15 * uHit;
                vec3 c = vec3(cos(a), 0.25 * sin(a * 1.3 + fi) + 0.30 * uLfo2, sin(a)) * reach;
                d = smin(d, length(q - c) - 0.28, 0.62);
              }

              for (int i = 0; i < 3; i++)
              {
                float fi = float(i);
                float ph = fract(t * 0.085 + fi * 0.37);
                float grow = smoothstep(0.0, 0.82, ph);
                float snap = smoothstep(0.82, 1.0, ph);
                float len = (0.25 + 0.95 * grow * grow + 0.45 * uBass) * (1.0 - snap);
                float ang = fi * 2.1 + 0.9 + 0.15 * sin(t * 0.2 + fi);
                vec3 top = vec3(0.32 * cos(ang), -0.32, 0.32 * sin(ang));
                vec3 tip = top + vec3(0.07 * sin(t * 0.7 + fi * 3.0), -len, 0.07 * cos(t * 0.6 + fi * 2.0));
                vec3 pa = q - top, ba = tip - top;
                float h = clamp(dot(pa, ba) / max(dot(ba, ba), 1e-4), 0.0, 1.0);
                float neck = mix(0.17, 0.045 + 0.05 * (1.0 - grow), smoothstep(0.0, 0.7, h));
                float rad = neck + 0.12 * smoothstep(0.65, 1.0, h) * (0.55 + 0.45 * grow) * (1.0 - snap);
                d = smin(d, length(pa - ba * h) - rad, 0.24);
              }

              d += (fbm3(q * 1.25 + vec3(0.0, -t * 0.32, t * 0.1)) - 0.5) * (0.10 + 0.22 * uMid + 0.10 * uRise);
              float sp = noise3(q * 2.8 + vec3(0.0, -t * 0.45, 0.0));
              d -= sp * sp * (0.004 + 0.12 * uHigh + 0.05 * uSnare);
              return d * 0.5;
            }

            vec3 env(vec3 d)
            {
              float az = atan(d.z, d.x);
              vec3 c = vec3(0.015, 0.020, 0.032);
              c += mix(uP2, uP3, 0.5 + 0.5 * sin(az + uT * 0.05)) * 0.22 * smoothstep(-0.1, 1.0, d.y);
              c += uP1 * 0.12 * smoothstep(0.0, -1.0, d.y);
              float box = smoothstep(0.60, 0.68, d.y) * smoothstep(0.80, 0.60, abs(sin(az * 0.5 + 0.5)));
              c += vec3(1.0, 0.98, 0.96) * box * 2.8;
              float stripA = smoothstep(0.13, 0.07, abs(sin(az - 1.0))) * smoothstep(-0.25, -0.05, d.y) * smoothstep(0.58, 0.40, d.y);
              c += uP2 * stripA * 2.2;
              float stripB = smoothstep(0.10, 0.05, abs(sin(az + 0.7))) * smoothstep(-0.55, -0.35, d.y) * smoothstep(0.30, 0.10, d.y);
              c += uP0 * stripB * 1.8;
              float stripC = smoothstep(0.08, 0.04, abs(sin(az * 0.5 + 2.2))) * smoothstep(-0.1, 0.1, d.y) * smoothstep(0.5, 0.3, d.y);
              c += uP3 * stripC * 1.6;
              c += pal(0.55 + 0.15 * az / 3.14159) * exp(-d.y * d.y * 70.0) * 0.95;
              return c;
            }

            vec3 shadeMaterial(int mat, vec3 pos, vec3 n, vec3 rd, vec3 refDir, vec3 refl, float fres, float nv, float sss, float ao)
            {
              vec3 key = normalize(vec3(-0.5, 0.75, -0.4));
              float glint = pow(max(dot(refDir, key), 0.0), 220.0);
              float sheen = pow(max(dot(refDir, key), 0.0), 24.0);

              if (mat == 0) // Mercury: bright liquid chrome
              {
                vec3 chrome = refl * mix(vec3(0.75, 0.80, 0.88), pal(0.5 + 0.25 * n.y + 0.18 * n.x), 0.22 + 0.28 * uLev);
                chrome += vec3(1.0, 0.99, 0.97) * (glint * 2.6 + sheen * 0.22);
                chrome += pal(fres * 1.2 + uT * 0.02) * fres * (0.18 + 0.45 * uLev);
                return chrome * ao;
              }
              else if (mat == 1) // Obsidian: dark gunmetal + electric SSS
              {
                vec3 tint = mix(vec3(0.08, 0.09, 0.12), pal(0.5 + 0.2 * n.y + 0.15 * n.x), 0.06 + 0.20 * uLev);
                vec3 s = refl * tint * (0.25 + 1.65 * fres) + vec3(0.012, 0.014, 0.018) * (0.5 + 0.5 * n.y);
                s += vec3(1.0, 0.98, 0.96) * (glint * 2.2 + sheen * 0.10);
                s += mix(uP1, uP3, 0.5 + 0.5 * n.y) * pow(sss, 2.0) * (0.18 + 0.65 * uBass + 0.75 * uKick + 0.35 * uRise);
                s += uP3 * pow(1.0 - nv, 5.0) * (0.28 + 0.65 * uLev + 0.55 * uKick);
                return s * ao;
              }
              else if (mat == 2) // Oil Slick: thin-film rainbow interference
              {
                vec3 irid = 0.5 + 0.5 * cos(6.28318 * (vec3(0.0, 0.33, 0.67) + fres * 2.2 + n.x * 0.45 + n.y * 0.35 + uT * 0.04));
                vec3 s = refl * mix(vec3(0.18, 0.20, 0.24), irid, 0.55 + 0.35 * fres) * (0.45 + 1.55 * fres);
                s += pal(fres * 1.6 + n.y * 0.4 + uT * 0.02) * fres * (0.35 + 0.70 * uLev + 0.4 * uSnare);
                s += vec3(1.0, 0.98, 0.96) * (glint * 2.4 + sheen * 0.16);
                return s * ao;
              }
              else // Molten: basalt crust + glowing magma cracks
              {
                // Thresholded value noise shows its axis grid as square blotches, so rotate between
                // octaves, warp the domain, and use the noise's ridges as the cracks.
                const mat3 rq = mat3(0.00, 0.80, 0.60, -0.80, 0.36, -0.48, -0.60, -0.48, 0.64);
                vec3 q = rq * (pos * 2.6) + vec3(0.0, -uGooT * 0.30, 0.0);
                q += 0.85 * vec3(fbm3(q * 0.6 + vec3(1.3, 0.0, 2.1)), fbm3(q * 0.6 + vec3(7.1, 3.3, 0.4)), fbm3(q * 0.6 + vec3(4.2, 8.8, 5.5)));
                float nA = noise3(q), nB = noise3(rq * q * 2.03 + vec3(3.1)), nC = noise3(rq * rq * q * 4.01 + vec3(9.7));
                float n = (nA * 0.57 + nB * 0.29 + nC * 0.14);
                float ridge = 1.0 - abs(2.0 * n - 1.0);
                float crack = smoothstep(0.84, 0.985, ridge) * (0.55 + 0.45 * smoothstep(0.35, 0.65, nB));
                vec3 magma = mix(uP0, uP2, crack) * (1.2 + 2.4 * uBass + 2.2 * uKick + 1.2 * uRise);
                vec3 crust = refl * vec3(0.12, 0.10, 0.10) * (0.20 + 0.95 * fres) + vec3(1.0, 0.92, 0.82) * glint * 1.4;
                vec3 s = mix(crust, magma, clamp(pow(crack, 1.2) * 0.95 + pow(sss, 2.2) * 0.25 * (0.4 + uBass + uKick), 0.0, 1.0));
                s += uP0 * pow(1.0 - nv, 4.5) * (0.35 + 0.85 * uKick);
                return s * ao;
              }
            }

            void main()
            {
              float asp = uResRender.x / max(1.0, uResRender.y);
              vec2 uv = vUv;
              vec2 p = (uv - 0.5) * vec2(asp, 1.0);
              float S = uResRender.y / 400.0;

              vec3 col = mix(vec3(0.010, 0.012, 0.022), vec3(0.020, 0.024, 0.044), uv.y);
              col += pal(0.68 + uT * 0.004) * (0.18 + 0.25 * uRise + 0.38 * uLev) * exp(-dot(p, p) * 2.2);

              vec2 gp = p * 14.0 + vec2(0.0, -uT * 0.07);
              vec2 gi = floor(gp), gf = fract(gp) - 0.5;
              float star = hash(gi);
              vec2 so = vec2(hash(gi + 3.7), hash(gi + 9.1)) - 0.5;
              float mote = smoothstep(0.07, 0.0, length(gf - so * 0.6)) * step(0.88, star);
              col += pal(star * 3.0) * mote * (0.15 + 1.5 * uHigh + 0.8 * uSnare) * (0.5 + 0.5 * sin(uT * 0.7 + star * 40.0));

              float spv = spec(uv.x) * 0.32;
              float fill = smoothstep(spv + 0.004, spv - 0.004, uv.y);
              float edge = exp(-abs(uv.y - spv) * uResRender.y / (4.0 * S)) * step(0.012, spv);
              col += pal(uv.x * 0.55) * (fill * 0.22 * (1.0 - uv.y / 0.36) + edge * 0.52) * mix(0.65, 1.0, uGlow);

              float under = exp(-(p.x * p.x * 8.0 + (p.y + 0.43) * (p.y + 0.43) * 380.0));
              float caustic = 0.5 + 0.5 * cos(length(p - vec2(0.0, -0.43)) * 28.0 - uT * 2.2 - 6.0 * uKick);
              col *= 1.0 - 0.5 * under;
              col += pal(0.55) * under * (0.16 + 0.85 * uBass + 0.65 * uKick);
              col += pal(0.58) * under * caustic * (0.22 * uBass + 0.48 * uKick);

              vec3 ro = vec3(0.0, 0.0, -uDist);
              vec3 rd = normalize(vec3(p, 1.35));
              ro.yz = rot(uPitch) * ro.yz; rd.yz = rot(uPitch) * rd.yz;
              ro.xz = rot(uYaw) * ro.xz;   rd.xz = rot(uYaw) * rd.xz;

              float halo = 0.0, tt = 0.0, nearest = 10.0;
              bool isHit = false;
              float b = dot(ro, rd);
              float disc = b * b - (dot(ro, ro) - 3.0 * 3.0);
              if (disc > 0.0)
              {
                float sq = sqrt(disc);
                float tEnd = -b + sq;
                tt = max(-b - sq, 0.0);
                for (int i = 0; i < 88; i++)
                {
                  float d = map(ro + rd * tt);
                  nearest = min(nearest, d / max(0.001, tt));
                  halo += exp(-max(d, 0.0) * 7.5) * 0.015;
                  if (d < 0.0012 * tt) { isHit = true; break; }
                  tt += d;
                  if (tt > tEnd) break;
                }
              }

              vec3 surf = vec3(0.0);
              float cover = 0.0;
              if (isHit)
              {
                vec3 pos = ro + rd * tt;
                float eps = max(0.0018, 1.6 / uResRender.y);
                vec2 k = vec2(1.0, -1.0) * eps;
                vec3 n = normalize(k.xyy * map(pos + k.xyy) + k.yyx * map(pos + k.yyx)
                                 + k.yxy * map(pos + k.yxy) + k.xxx * map(pos + k.xxx));
                float nv = max(dot(n, -rd), 0.0);
                float fres = pow(1.0 - nv, 4.0);
                float ao = 1.0 - 0.6 * clamp((0.22 - map(pos + n * 0.22) / 0.6) * 3.0, 0.0, 1.0);
                float sss = clamp(0.55 - abs(map(pos + rd * 0.25)) * 4.5, 0.0, 1.0);

                vec3 refDir = reflect(rd, n);
                vec3 dispAxis = normalize(cross(refDir, vec3(0.0, 1.0, 0.1)) + vec3(1e-4));
                float dispAmt = (0.012 + 0.025 * uHigh + 0.02 * uSnare) * fres;
                vec3 refl = vec3(env(normalize(refDir + dispAxis * dispAmt)).r,
                                 env(refDir).g,
                                 env(normalize(refDir - dispAxis * dispAmt)).b);

                vec3 mA = shadeMaterial(uMatA, pos, n, rd, refDir, refl, fres, nv, sss, ao);
                if (uMorph < 0.999)
                {
                  vec3 mB = shadeMaterial(uMatB, pos, n, rd, refDir, refl, fres, nv, sss, ao);
                  float mm = uMorph * uMorph * (3.0 - 2.0 * uMorph);
                  surf = mix(mA, mB, mm);
                }
                else
                  surf = mA;

                surf *= 1.0 + 0.55 * uKick + 0.30 * uRise;
                cover = 1.0;
              }
              else
              {
                float edgeMist = smoothstep(0.012, 0.0012, nearest);
                col += uP3 * edgeMist * (0.15 + 0.35 * uLev + 0.25 * uRise);
              }
              col = mix(col, surf, cover);
              col += pal(0.62 + uLfo1 * 0.08) * halo * (0.30 + 1.5 * uLev + 1.2 * uKick + 0.8 * uRise) * (1.0 - 0.6 * cover);
              col *= 0.80 + 0.20 * uGate;
              o = vec4(clamp(col, 0.0, 6.0), 1.0);
            })");

        pBloom = gl.compile (H + R"(uniform sampler2D uS; uniform vec2 uTx;
            void main(){
              vec3 c = 0.25 * (
                texture(uS, vUv + vec2(-uTx.x, -uTx.y)).rgb +
                texture(uS, vUv + vec2( uTx.x, -uTx.y)).rgb +
                texture(uS, vUv + vec2(-uTx.x,  uTx.y)).rgb +
                texture(uS, vUv + vec2( uTx.x,  uTx.y)).rgb);
              float l = dot(max(c, vec3(0.0)), vec3(0.2126, 0.7152, 0.0722));
              vec3 g = max(c, vec3(0.0)) * smoothstep(0.35, 1.25, l);
              o = vec4(clamp(g, 0.0, 4.0), 1.0);
            })");

        pComp = gl.compile (H + R"(uniform sampler2D uScene, uBloom; uniform float uLev, uHit, uRise, uAsp;
            void main(){
              vec2 q = vUv - 0.5;
              vec2 disp = q * (0.003 * uHit);
              vec3 sc = vec3(texture(uScene, vUv + disp).r, texture(uScene, vUv).g, texture(uScene, vUv - disp).b);
              vec3 bl = texture(uBloom, vUv).rgb;
              vec3 col = sc + bl * (0.45 + 0.22 * uLev + 0.28 * uHit + 0.16 * uRise);
              vec2 vq = q; vq.x *= uAsp * 0.75;
              col *= 1.0 - dot(vq, vq) * 0.28;
              float l = dot(col, vec3(0.2126, 0.7152, 0.0722));
              float ml = 1.0 - exp(-l * 1.45);
              vec3 hueCol = (col / (l + 1e-4)) * ml;
              col = mix(hueCol, 1.0 - exp(-col * 1.45), smoothstep(0.8, 2.5, l) * 0.45);
              o = vec4(frameMask(clamp(col, 0.0, 1.0), vUv), 1.0);
            })");

        return pRay && pBloom && pComp;
    }

    void release (VizGL& gl) override
    {
        pRay.reset(); pBloom.reset(); pComp.reset();
        gl.freeTarget (sceneFbo); gl.freeTarget (bloomA); gl.freeTarget (bloomB);
        sceneW = sceneH = bloomW = bloomH = 0;
    }

    void setSubMode (int idx, bool immediate) override
    {
        const int next = juce::jlimit (0, 3, idx);
        if (immediate) { matA = matB = next; morph = 1.0f; return; }
        if (next == matB) return;
        matA = matB;
        matB = next;
        morph = 0.0f;
    }
    int getSubMode() const override { return matB; }
    int numSubModes() const override { return 4; }
    void onWheel (float delta) override { camDist = juce::jlimit (3.1f, 5.4f, camDist - delta * 0.25f); }

    void step (VizGL& gl, float dt, const std::vector<VizDrag>& drags) override
    {
        t += dt;
        const auto& a = gl.audio;
        if (a.kickHit > 0.1f) sPulse.v += 4.8f * a.kickHit;
        const int subs = juce::jmax (1, (int) std::ceil (dt * 240.0f));
        const float h = dt / (float) subs;
        for (int s = 0; s < subs; ++s)
        {
            sSub.step  (a.sub,   h, 28.0f, 6.8f);
            sBass.step (a.bass,  h, 24.0f, 6.2f);
            sMid.step  (a.mid,   h, 12.0f, 5.0f);
            sHigh.step (a.high,  h, 16.0f, 7.0f);
            sLevel.step(a.level, h, 20.0f, 8.0f);
            sPulse.step(0.0f,    h, 30.0f, 3.8f);
            sLfo1.step (a.lfo1,  h,  5.0f, 4.2f);
            sLfo2.step (a.lfo2,  h,  5.0f, 4.2f);
            sGate.step (a.gate,  h, 25.0f, 10.0f);
            sRise.step (a.rise,  h,  8.0f, 5.5f);
        }
        gooT += dt * (0.32f + 0.24f * juce::jlimit (0.0f, 1.0f, sLevel.x) + 0.16f * sRise.x);

        for (const auto& d : drags)
        {
            velYaw += d.dx * 11.0f;
            velPitch -= d.dy * 9.0f;
        }
        camYaw += velYaw * dt;
        camPitch = juce::jlimit (-1.1f, 1.1f, camPitch + velPitch * dt);
        velYaw *= std::exp (-dt * 4.5f);
        velPitch *= std::exp (-dt * 4.5f);

        if (morph < 1.0f)
        {
            morph = juce::jmin (1.0f, morph + dt * 0.85f);
            if (morph >= 1.0f) matA = matB;
        }
    }

    void draw (VizGL& gl, int w, int h) override
    {
        using namespace juce::gl;
        GLint maxTex = 4096;
        glGetIntegerv (GL_MAX_TEXTURE_SIZE, &maxTex);
        const int rw = juce::jlimit (256, (int) maxTex, (int) std::round ((float) w * gl.renderScale));
        const int rh = juce::jlimit (144, (int) maxTex, (int) std::round ((float) h * gl.renderScale));
        if (rw != sceneW || rh != sceneH || sceneFbo.fbo == 0)
        {
            gl.freeTarget (sceneFbo); gl.freeTarget (bloomA); gl.freeTarget (bloomB);
            sceneW = rw; sceneH = rh;
            bloomW = juce::jmax (128, rw / 4);
            bloomH = juce::jmax (72, rh / 4);
            sceneFbo = gl.makeTarget (sceneW, sceneH, GL_RGBA16F, GL_HALF_FLOAT, GL_LINEAR, GL_CLAMP_TO_EDGE);
            bloomA   = gl.makeTarget (bloomW, bloomH, GL_RGBA16F, GL_HALF_FLOAT, GL_LINEAR, GL_CLAMP_TO_EDGE);
            bloomB   = gl.makeTarget (bloomW, bloomH, GL_RGBA16F, GL_HALF_FLOAT, GL_LINEAR, GL_CLAMP_TO_EDGE);
        }

        const auto& a = gl.audio;
        pRay->use();
        gl.bindTex (*pRay, "uAudio", 0, gl.audioTex);
        pRay->setUniform ("uResRender", (GLfloat) sceneW, (GLfloat) sceneH);
        pRay->setUniform ("uT", t);
        pRay->setUniform ("uGooT", gooT);
        pRay->setUniform ("uSub",   juce::jlimit (0.0f, 1.3f, sSub.x));
        pRay->setUniform ("uBass",  juce::jlimit (0.0f, 1.3f, sBass.x));
        pRay->setUniform ("uMid",   juce::jlimit (0.0f, 1.3f, sMid.x));
        pRay->setUniform ("uHigh",  juce::jlimit (0.0f, 1.3f, sHigh.x));
        pRay->setUniform ("uLev",   juce::jlimit (0.0f, 1.3f, sLevel.x));
        pRay->setUniform ("uHit",   juce::jlimit (-0.5f, 1.3f, sPulse.x));
        pRay->setUniform ("uKick",  a.kickEnv);
        pRay->setUniform ("uSnare", a.snareEnv);
        pRay->setUniform ("uRise",  juce::jlimit (0.0f, 1.0f, sRise.x));
        pRay->setUniform ("uLfo1",  juce::jlimit (-1.2f, 1.2f, sLfo1.x));
        pRay->setUniform ("uLfo2",  juce::jlimit (-1.2f, 1.2f, sLfo2.x));
        pRay->setUniform ("uGate",  juce::jlimit (0.0f, 1.0f, sGate.x));
        pRay->setUniform ("uGlow",  gl.look.glow);
        pRay->setUniform ("uDark",  gl.look.dark);
        pRay->setUniform ("uYaw",   camYaw + t * 0.05f);
        pRay->setUniform ("uPitch", camPitch);
        pRay->setUniform ("uDist",  camDist);
        pRay->setUniform ("uMorph", morph);
        pRay->setUniform ("uMatA",  (GLint) matA);
        pRay->setUniform ("uMatB",  (GLint) matB);
        gl.setFrameUniforms (*pRay, sceneW, sceneH);
        gl.bindTarget (sceneFbo); gl.drawQuad();

        pBloom->use();
        gl.bindTex (*pBloom, "uS", 0, sceneFbo.tex);
        pBloom->setUniform ("uTx", 1.0f / (float) sceneW, 1.0f / (float) sceneH);
        gl.setFrameUniforms (*pBloom, bloomW, bloomH);
        gl.bindTarget (bloomA); gl.drawQuad();

        gl.blurBloom (bloomA, bloomB, 1.65f);

        gl.bindScreen (w, h);
        pComp->use();
        gl.bindTex (*pComp, "uScene", 0, sceneFbo.tex);
        gl.bindTex (*pComp, "uBloom", 1, bloomA.tex);
        pComp->setUniform ("uLev",  a.level);
        pComp->setUniform ("uHit",  a.hitEnv);
        pComp->setUniform ("uRise", a.rise);
        pComp->setUniform ("uAsp",  gl.aspect);
        gl.setFrameUniforms (*pComp, w, h);
        gl.drawQuad();
    }

private:
    struct Spring
    {
        float x = 0.0f, v = 0.0f;
        void step (float target, float dt, float k, float c) noexcept { v += (k * (target - x) - c * v) * dt; x += v * dt; }
    };
    Spring sSub, sBass, sMid, sHigh, sLevel, sPulse, sLfo1, sLfo2, sGate, sRise;
    int matA = 0, matB = 0, sceneW = 0, sceneH = 0, bloomW = 0, bloomH = 0;
    float t = 0.0f, gooT = 0.0f, morph = 1.0f, camYaw = 0.0f, camPitch = 0.05f, velYaw = 0.0f, velPitch = 0.0f, camDist = 4.0f;
    VizTarget sceneFbo, bloomA, bloomB;
    std::unique_ptr<juce::OpenGLShaderProgram> pRay, pBloom, pComp;
};

//==============================================================================
// World 1: GPU-Accelerated Particles (262,144 particles @ 4K, 129,600 in plugin)
//   Ping-pong GL_RGBA32F pos/vel textures, 10 morphing 2D/3D forms, HDR GL_RGBA16F
//   motion trails + quarter-res HDR bloom.
//==============================================================================
class ParticleWorld : public VizWorld
{
public:
    bool create (VizGL& gl) override
    {
        using namespace juce::gl;
        side = gl.quality == VizQuality::Standalone4K ? 512 : 360;
        const int n = side * side;
        std::vector<float> seedData ((size_t) n * 4);
        std::vector<float> posData ((size_t) n * 4);
        std::vector<float> velData ((size_t) n * 4, 0.0f);
        juce::Random r (1234);
        for (int i = 0; i < n; ++i)
        {
            const float u = r.nextFloat(), v = r.nextFloat(), w = r.nextFloat(), rn = r.nextFloat();
            seedData[(size_t) i * 4 + 0] = u;
            seedData[(size_t) i * 4 + 1] = v;
            seedData[(size_t) i * 4 + 2] = w;
            seedData[(size_t) i * 4 + 3] = rn;
            const float a = u * 6.2831853f, d = std::sqrt (v) * 0.85f;
            posData[(size_t) i * 4 + 0] = d * std::cos (a);
            posData[(size_t) i * 4 + 1] = d * std::sin (a);
            posData[(size_t) i * 4 + 2] = 0.0f;
            posData[(size_t) i * 4 + 3] = 1.0f;
        }
        seedTex = gl.makeTarget (side, side, GL_RGBA32F, GL_FLOAT, GL_NEAREST, GL_CLAMP_TO_EDGE, seedData.data());
        pos = { gl.makeTarget (side, side, GL_RGBA32F, GL_FLOAT, GL_NEAREST, GL_CLAMP_TO_EDGE, posData.data()),
                gl.makeTarget (side, side, GL_RGBA32F, GL_FLOAT, GL_NEAREST, GL_CLAMP_TO_EDGE, posData.data()) };
        vel = { gl.makeTarget (side, side, GL_RGBA32F, GL_FLOAT, GL_NEAREST, GL_CLAMP_TO_EDGE, velData.data()),
                gl.makeTarget (side, side, GL_RGBA32F, GL_FLOAT, GL_NEAREST, GL_CLAMP_TO_EDGE, velData.data()) };

        curSeed = makeParams (gl.rng);
        nxtSeed = makeParams (gl.rng);

        const auto H = gl.head();
        pSimVel = gl.compile (H + R"(uniform sampler2D uPos, uVel, uSeed, uAudio;
            uniform float uDt, uT, uAsp, uSub, uBass, uMid, uHigh, uKick, uSnare, uRise, uLfo1, uLfo2, uMorph, uSide;
            uniform int uFormA, uFormB, uNumDrags;
            uniform vec4 uDrags[4]; // x,y in [-aspect..aspect, -1..1], dx, dy
            uniform vec4 uSeedA, uSeedB; // k, m, n1, n2
            uniform vec4 uExtraA, uExtraB; // n3, norm, seed, hueShift

            float specAt(float u){
              float m = u < 0.5 ? u * 2.0 : (1.0 - u) * 2.0;
              return texture(uAudio, vec2(clamp(m, 0.01, 0.99), 0.25)).r;
            }
            float superformula(vec4 sd, float n3, float norm, float th){
              float a = pow(abs(cos(sd.y * th * 0.25)), sd.w);
              float b = pow(abs(sin(sd.y * th * 0.25)), n3);
              return min(4.0, pow(a + b + 1e-6, -1.0 / sd.z)) * norm;
            }
            void project(float X, float Y, float Z, float yaw, float pitch, out float x, out float y, out float depth){
              float cy = cos(yaw), sy = sin(yaw), cp = cos(pitch), sp = sin(pitch);
              float x1 = X * cy + Z * sy, z1 = -X * sy + Z * cy;
              float y1 = Y * cp - z1 * sp, z2 = Y * sp + z1 * cp;
              float persp = 1.0 / (1.0 + z2 * 0.45);
              x = x1 * persp; y = y1 * persp; depth = z2;
            }

            vec4 formTarget(int fType, vec4 sd, vec4 ex, vec4 s, int idx, int total)
            {
              float u = s.x, v = s.y, w = s.z;
              float t = uT;
              float swell = 0.78 + 0.14 * uBass + 0.10 * uSub + 0.08 * uRise;
              float rotA = uLfo1 * 0.30;
              float yaw = t * 0.14 + uLfo1 * 0.40;
              float pitch = 0.24 * sin(t * 0.11) + uLfo2 * 0.25;
              float x = 0.0, y = 0.0, hue = 0.0, br = 1.0;

              if (fType == 0) // Flower
              {
                if (w < 0.10)
                {
                  float th = u * 6.2831853 + t * 0.2;
                  float r = (0.10 + 0.02 * (v - 0.5)) * (1.0 + 0.28 * uBass);
                  x = r * cos(th); y = r * sin(th); hue = 0.48; br = 1.3;
                }
                else
                {
                  int layer = min(2, int(v * 3.0));
                  float dir = (layer == 1) ? -1.0 : 1.0;
                  float th = u * 6.2831853 + dir * t * 0.05 + float(layer) * 3.14159 / sd.x + rotA;
                  float petal = pow(abs(cos(0.5 * sd.x * th)), 0.75);
                  bool edge = w > 0.42;
                  float fill = edge ? 1.0 : sqrt(max(0.0, (w - 0.10) / 0.32));
                  float R = (0.30 + 0.21 * float(layer)) * swell * (1.0 + 0.20 * specAt(u));
                  float r = R * (0.30 + 0.70 * petal) * fill;
                  x = r * cos(th); y = r * sin(th);
                  hue = 0.80 + 0.08 * float(layer) + 0.20 * petal + ex.w * 0.3;
                  br = edge ? 1.0 : 0.45;
                }
              }
              else if (fType == 1) // Portal
              {
                if (w < 0.62)
                {
                  float th = u * 6.2831853 + t * 0.03 + rotA;
                  float r = 0.58 * swell + (v - 0.5) * (0.04 + 0.08 * uMid) + 0.08 * specAt(u);
                  x = r * cos(th); y = r * sin(th); hue = 0.08 + 0.06 * v; br = 1.0 + 0.35 * uHigh;
                }
                else if (w < 0.70)
                {
                  int arm = min(3, int(v * 4.0));
                  float ang = float(arm) * 1.5707963 + 0.7853982 + t * 0.02 + rotA;
                  float len = pow(u, 2.4) * 0.32 * (1.0 + 0.45 * uBass);
                  float jit = (w - 0.66) * 0.05;
                  x = len * cos(ang) - jit * sin(ang); y = len * sin(ang) + jit * cos(ang);
                  hue = 0.10; br = 1.5;
                }
                else
                {
                  x = (u * 2.0 - 1.0) * uAsp * 0.90 + 0.02 * sin(t * 0.10 + v * 20.0);
                  y = (v * 2.0 - 1.0) * 0.88 + 0.02 * cos(t * 0.08 + u * 17.0);
                  hue = 0.62 + 0.1 * w; br = 0.50 + 0.9 * uHigh * w;
                }
              }
              else if (fType == 2) // Ribbon
              {
                bool sec = w > 0.55;
                float ph = ex.z + (sec ? 2.4 : 0.0);
                float cx = (u - 0.5) * 1.76 * uAsp;
                float cy = 0.24 * sin(2.6 * u * 3.14159 + t * 0.30 + ph) + 0.11 * sin(6.3 * u + t * 0.55 + ph);
                float twist = 2.4 * u * 3.14159 + t * 0.40 * (1.0 + 0.7 * uMid) + ph;
                float width = 0.24 * (1.0 + 0.25 * uBass + 0.12 * uRise);
                float off = (v - 0.5) * width;
                x = cx + off * sin(twist) * 0.45;
                y = (cy + off * cos(twist)) * (sec ? -0.85 : 1.0) + (sec ? 0.06 : 0.0);
                y *= 1.0 + 0.18 * uLfo2;
                hue = 0.5 + 0.35 * cos(twist) + 0.25 * v + (sec ? 0.3 : 0.0);
                br = 0.45 + 0.75 * abs(sin(twist));
              }
              else if (fType == 3) // Bloom
              {
                int layer = min(3, int(v * 4.0));
                float dir = (layer == 1 || layer == 3) ? -1.0 : 1.0;
                float th = u * 6.2831853 + dir * t * 0.04 + rotA;
                float r0 = superformula(sd, ex.x, ex.y, th);
                bool edge = w > 0.35;
                float fill = edge ? 1.0 : sqrt(w / 0.35);
                float r = r0 * (0.18 + 0.14 * float(layer)) * swell * (1.0 + 0.18 * specAt(u)) * fill;
                x = r * cos(th); y = r * sin(th);
                hue = ex.w + 0.15 * float(layer) + 0.3 * r0;
                br = edge ? 1.0 : 0.4;
              }
              else if (fType == 4) // Galaxy
              {
                int arms = 2 + (int(sd.x) % 3);
                int arm = min(arms - 1, int(v * float(arms)));
                float r = pow(u, 0.55) * 0.78 * swell;
                float th = float(arm) * 6.2831853 / float(arms) + r * 5.0 + t * 0.10 + rotA + (w - 0.5) * 0.65 * (1.0 - r);
                float rr = r * (1.0 + 0.18 * specAt(u));
                x = rr * cos(th); y = rr * sin(th) * 0.82;
                hue = 0.62 - 0.45 * r + ex.w * 0.2;
                br = 0.35 + 0.85 * (1.0 - r);
              }
              else if (fType == 5) // Lotus
              {
                int petal = min(7, int(v * 8.0));
                bool inner = w < 0.4;
                float a = float(petal) * 0.7853982 + (inner ? 0.3927 : 0.0) + t * (inner ? -0.05 : 0.05) + rotA;
                float R = (inner ? 0.15 : 0.26) * swell * (1.0 + 0.18 * specAt(u));
                float th = u * 6.2831853;
                x = R * cos(a) + R * cos(th); y = R * sin(a) + R * sin(th);
                hue = 0.85 + 0.06 * float(petal) / 8.0 + (inner ? 0.2 : 0.0) + ex.w * 0.2;
                br = inner ? 0.8 : 1.0;
              }
              else if (fType == 6) // Knot
              {
                float P = sd.x <= 6.0 ? 2.0 : 3.0;
                float Q = P == 2.0 ? 3.0 : 5.0;
                float ang = u * 6.2831853;
                float rr = 0.38 + 0.16 * cos(Q * ang);
                float sc = swell * (1.0 + 0.15 * specAt(u));
                float X = (rr * cos(P * ang) + (v - 0.5) * 0.04) * sc;
                float Z = (rr * sin(P * ang) + (w - 0.5) * 0.04) * sc;
                float Y = (0.18 * sin(Q * ang) + (v - w) * 0.03) * sc;
                float depth;
                project(X, Y, Z, yaw, pitch, x, y, depth);
                hue = u + ex.w;
                br = 0.55 + 0.65 * clamp(0.5 - depth, 0.0, 1.0);
              }
              else if (fType == 7) // Sphere
              {
                float z = 1.0 - 2.0 * (float(idx) + 0.5) / float(total);
                float rad = sqrt(max(0.0, 1.0 - z * z));
                float th = float(idx) * 2.3999632;
                float R = 0.54 * swell * (1.0 + 0.20 * specAt(abs(z) * 0.5));
                float depth;
                project(rad * cos(th) * R, z * R, rad * sin(th) * R, yaw, pitch, x, y, depth);
                hue = 0.55 + 0.3 * z + ex.w;
                br = depth < 0.0 ? 1.0 : 0.3;
              }
              else if (fType == 8) // Helix
              {
                float X = (u - 0.5) * 1.72 * uAsp;
                float ang = u * 18.0 + t * 0.9 + ex.z;
                float R = 0.25 * swell * (1.0 + 0.20 * specAt(u));
                float Y, Z; int strand = 0;
                if (w > 0.85)
                {
                  float sq = floor(u * 36.0) / 36.0;
                  float a2 = sq * 18.0 + t * 0.9 + ex.z;
                  float k = v * 2.0 - 1.0;
                  x = (sq - 0.5) * 1.72 * uAsp;
                  Y = R * cos(a2) * k; Z = R * sin(a2) * k; strand = 2;
                }
                else
                {
                  float signS = w < 0.425 ? 1.0 : -1.0;
                  strand = signS > 0.0 ? 0 : 1;
                  x = X; Y = signS * R * cos(ang) + (v - 0.5) * 0.02; Z = signS * R * sin(ang);
                }
                float persp = 1.0 / (1.0 + Z * 0.8);
                y = Y * persp * (1.0 + 0.18 * uLfo2);
                hue = u * 0.8 + float(strand) * 0.33 + ex.w;
                br = (strand == 2 ? 0.6 : 1.0) * (0.55 + 0.55 * clamp(0.5 - Z * 2.0, 0.0, 1.0));
              }
              else // Tunnel
              {
                int ring = min(13, int(v * 14.0));
                float z = float(ring) / 14.0 - t * 0.12 * (1.0 + 0.6 * uBass);
                z -= floor(z);
                float th = u * 6.2831853 + float(ring) * 0.3 + rotA;
                float r = min(1.05, 0.08 / (z + 0.08)) * (1.0 + 0.16 * specAt(u)) * (1.0 + 0.12 * uBass);
                x = r * cos(th); y = r * sin(th);
                hue = float(ring) / 14.0 + ex.w;
                br = clamp(z * 8.0, 0.0, 1.0) * (1.0 - z) * 1.45;
              }
              if (!(fType == 1 && w >= 0.70))
              {
                x = clamp(x, -uAsp * 0.90, uAsp * 0.90);
                y = clamp(y, -0.88, 0.88);
              }
              return vec4(x, y, hue, br);
            }

            void main(){
              ivec2 ij = ivec2(gl_FragCoord.xy);
              int s = int(uSide);
              int idx = ij.y * s + ij.x;
              vec4 p  = texelFetch(uPos, ij, 0);
              vec4 vl = texelFetch(uVel, ij, 0);
              vec4 sd = texelFetch(uSeed, ij, 0);

              vec4 tgt = formTarget(uFormA, uSeedA, uExtraA, sd, idx, s * s);
              if (uMorph < 0.999)
              {
                vec4 tgtB = formTarget(uFormB, uSeedB, uExtraB, sd, idx, s * s);
                float sm = uMorph * uMorph * (3.0 - 2.0 * uMorph);
                tgt = mix(tgt, tgtB, sm);
              }

              vec2 pos = p.xy;
              vec2 vel = vl.xy;
              vec2 toTgt = tgt.xy - pos;
              float pull = 12.0 + 6.0 * uSub + 4.0 * uBass;
              vel += toTgt * (pull * uDt);

              // mid-frequency curl swirl
              float curlAng = n2(pos * 1.8 + vec2(uT * 0.25, -uT * 0.20)) * 6.2831853;
              vel += vec2(cos(curlAng), sin(curlAng)) * ((0.14 + 0.65 * uMid) * uDt);

              // kick radial burst + snare shimmer scatter (attenuated near viewport edges)
              float edgeMask = 1.0 - smoothstep(0.55, 0.98, length(pos / vec2(max(1.0, uAsp), 1.0)));
              vec2 radDir = length(pos) > 1e-4 ? normalize(pos) : vec2(cos(sd.x * 6.28318), sin(sd.x * 6.28318));
              vel += radDir * (uKick * (0.34 + 0.26 * sd.w) * edgeMask);
              vel += (vec2(hash(pos * 91.0 + uT), hash(pos * 47.0 - uT)) - 0.5) * (uSnare * 0.28 * edgeMask);

              // soft boundary restoring tether
              vec2 over = max(abs(pos) - vec2(uAsp * 0.90, 0.88), vec2(0.0));
              vel -= sign(pos) * over * (18.0 * uDt);

              // interactive mouse drag vortex
              for (int d = 0; d < 4; d++)
              {
                if (d >= uNumDrags) break;
                vec2 dp = pos - uDrags[d].xy;
                float r2 = dot(dp, dp) + 0.04;
                float inf = exp(-r2 * 4.5);
                vec2 tang = vec2(-dp.y, dp.x) / (length(dp) + 0.08);
                vel += (tang * 3.8 + uDrags[d].zw * 12.0) * inf * uDt * 8.0;
              }

              vel *= exp(-uDt * 6.0);
              if (any(isnan(vel)) || any(isinf(vel))) vel = vec2(0.0);
              vel = clamp(vel, vec2(-3.2), vec2(3.2));
              o = vec4(vel.x, vel.y, tgt.z, tgt.w);
            })");

        pSimPos = gl.compile (H + R"(uniform sampler2D uPos, uVel; uniform float uDt, uAsp;
            void main(){
              ivec2 ij = ivec2(gl_FragCoord.xy);
              vec4 p = texelFetch(uPos, ij, 0);
              vec4 v = texelFetch(uVel, ij, 0);
              vec2 np = p.xy + v.xy * uDt;
              if (any(isnan(np)) || any(isinf(np))) np = vec2(0.0);
              np = clamp(np, vec2(-uAsp * 0.98, -0.98), vec2(uAsp * 0.98, 0.98));
              o = vec4(np.x, np.y, p.z, p.w);
            })");

        pFade = gl.compile (H + R"(uniform sampler2D uTr; uniform float uFade;
            void main(){
              vec3 c = max(texture(uTr, vUv).rgb, vec3(0.0)) * uFade;
              o = vec4(c, 1.0);
            })");

        pPoints = gl.compile (
            R"(#version 150
            in vec3 vCol;
            out vec4 o;
            void main(){
              vec2 q = gl_PointCoord - 0.5;
              float r2 = dot(q, q);
              if (r2 > 0.25) discard;
              float g = exp(-r2 * 14.0);
              o = vec4(vCol * g, 1.0);
            })",
            R"(#version 150
            uniform sampler2D uPos, uVel;
            uniform float uSide, uAsp, uPx, uHigh, uSnare, uKick;
            uniform vec3 uP0, uP1, uP2, uP3;
            out vec3 vCol;
            vec3 pal(float h){
              float t = fract(h) * 4.0;
              vec3 c = mix(uP0, uP1, clamp(t, 0.0, 1.0));
              c = mix(c, uP2, clamp(t - 1.0, 0.0, 1.0));
              c = mix(c, uP3, clamp(t - 2.0, 0.0, 1.0));
              c = mix(c, uP0, clamp(t - 3.0, 0.0, 1.0));
              return c;
            }
            void main(){
              int s = int(uSide);
              int id = gl_VertexID;
              ivec2 ij = ivec2(id % s, id / s);
              vec4 p = texelFetch(uPos, ij, 0);
              vec4 v = texelFetch(uVel, ij, 0);
              gl_Position = vec4(p.x / max(0.5, uAsp), p.y, 0.0, 1.0);
              float br = v.w * (0.38 + 0.42 * uHigh + 0.55 * uKick + 0.30 * uSnare);
              vCol = pal(v.z) * br * 0.18;
              gl_PointSize = clamp((1.35 + 1.85 * uHigh + 1.35 * uSnare + 0.65 * v.w) * uPx, 1.2, 10.0);
            })");

        pBloom = gl.compile (H + R"(uniform sampler2D uS; uniform vec2 uTx;
            void main(){
              vec3 c = 0.25 * (
                texture(uS, vUv + vec2(-uTx.x, -uTx.y)).rgb +
                texture(uS, vUv + vec2( uTx.x, -uTx.y)).rgb +
                texture(uS, vUv + vec2(-uTx.x,  uTx.y)).rgb +
                texture(uS, vUv + vec2( uTx.x,  uTx.y)).rgb);
              float l = dot(max(c, vec3(0.0)), vec3(0.2126, 0.7152, 0.0722));
              vec3 g = max(c, vec3(0.0)) * smoothstep(0.32, 1.15, l);
              o = vec4(clamp(g, 0.0, 3.0), 1.0);
            })");

        pComp = gl.compile (H + R"(uniform sampler2D uTr, uBloom; uniform float uLev, uHit, uRise, uAsp;
            void main(){
              vec2 q = vUv - 0.5; q.x *= uAsp * 0.82;
              vec3 bg = vec3(0.010, 0.011, 0.020) + mix(uP3, uP0, 0.4) * 0.075 * exp(-dot(q, q) * 2.5) * (0.4 + 0.7 * uLev + 0.4 * uRise);
              vec3 sc = max(texture(uTr, vUv).rgb, vec3(0.0));
              vec3 bl = max(texture(uBloom, vUv).rgb, vec3(0.0));
              vec3 col = bg + sc + bl * (0.34 + 0.16 * uLev + 0.18 * uHit + 0.10 * uRise);
              col *= 1.0 - dot(q, q) * 0.24;
              float l = dot(col, vec3(0.2126, 0.7152, 0.0722));
              float ml = 1.0 - exp(-l * 1.45);
              vec3 hueCol = (col / (l + 1e-4)) * ml;
              col = mix(hueCol, 1.0 - exp(-col * 1.45), smoothstep(0.75, 2.4, l) * 0.42);
              o = vec4(frameMask(clamp(col, 0.0, 1.0), vUv), 1.0);
            })");

        return pSimVel && pSimPos && pFade && pPoints && pBloom && pComp;
    }

    void release (VizGL& gl) override
    {
        pSimVel.reset(); pSimPos.reset(); pFade.reset(); pPoints.reset(); pBloom.reset(); pComp.reset();
        gl.freeTarget (seedTex);
        gl.freePair (pos); gl.freePair (vel); gl.freePair (trail);
        gl.freeTarget (bloomA); gl.freeTarget (bloomB);
        tw = th = 0;
    }

    void setSubMode (int idx, bool immediate) override
    {
        const int next = juce::jlimit (0, 9, idx);
        if (immediate) { formA = formB = next; morph = 1.0f; return; }
        formA = formB;
        formB = next;
        curSeed = nxtSeed;
        nxtSeed = makeParams (rngLocal);
        morph = 0.0f;
    }
    int getSubMode() const override { return formB; }
    int numSubModes() const override { return 10; }

    void step (VizGL& gl, float dt, const std::vector<VizDrag>& drags) override
    {
        t += dt;
        if (morph < 1.0f)
        {
            morph = juce::jmin (1.0f, morph + dt * 0.55f);
            if (morph >= 1.0f) { formA = formB; curSeed = nxtSeed; }
        }

        const auto& a = gl.audio;
        pSimVel->use();
        gl.bindTex (*pSimVel, "uPos", 0, pos.r().tex);
        gl.bindTex (*pSimVel, "uVel", 1, vel.r().tex);
        gl.bindTex (*pSimVel, "uSeed", 2, seedTex.tex);
        gl.bindTex (*pSimVel, "uAudio", 3, gl.audioTex);
        pSimVel->setUniform ("uDt", dt);
        pSimVel->setUniform ("uT", t);
        pSimVel->setUniform ("uAsp", gl.aspect);
        pSimVel->setUniform ("uSub", a.sub);
        pSimVel->setUniform ("uBass", a.bass);
        pSimVel->setUniform ("uMid", a.mid);
        pSimVel->setUniform ("uHigh", a.high);
        pSimVel->setUniform ("uKick", a.kickHit);
        pSimVel->setUniform ("uSnare", a.snareHit);
        pSimVel->setUniform ("uRise", a.rise);
        pSimVel->setUniform ("uLfo1", a.lfo1);
        pSimVel->setUniform ("uLfo2", a.lfo2);
        pSimVel->setUniform ("uMorph", morph);
        pSimVel->setUniform ("uSide", (GLfloat) side);
        pSimVel->setUniform ("uFormA", (GLint) formA);
        pSimVel->setUniform ("uFormB", (GLint) formB);
        pSimVel->setUniform ("uSeedA", curSeed.k, curSeed.m, curSeed.n1, curSeed.n2);
        pSimVel->setUniform ("uSeedB", nxtSeed.k, nxtSeed.m, nxtSeed.n1, nxtSeed.n2);
        pSimVel->setUniform ("uExtraA", curSeed.n3, curSeed.norm, curSeed.seed, curSeed.hueShift);
        pSimVel->setUniform ("uExtraB", nxtSeed.n3, nxtSeed.norm, nxtSeed.seed, nxtSeed.hueShift);

        const int numD = juce::jmin (4, (int) drags.size());
        pSimVel->setUniform ("uNumDrags", (GLint) numD);
        float dragBuf[16] {};
        for (int i = 0; i < numD; ++i)
        {
            dragBuf[i * 4 + 0] = (drags[(size_t) i].x * 2.0f - 1.0f) * gl.aspect;
            dragBuf[i * 4 + 1] = drags[(size_t) i].y * 2.0f - 1.0f;
            dragBuf[i * 4 + 2] = drags[(size_t) i].dx * gl.aspect;
            dragBuf[i * 4 + 3] = drags[(size_t) i].dy;
        }
        if (const GLint loc = juce::gl::glGetUniformLocation (pSimVel->getProgramID(), "uDrags"); loc >= 0)
            juce::gl::glUniform4fv (loc, 4, dragBuf);

        gl.bindTarget (vel.w()); gl.drawQuad(); vel.swap();

        pSimPos->use();
        gl.bindTex (*pSimPos, "uPos", 0, pos.r().tex);
        gl.bindTex (*pSimPos, "uVel", 1, vel.r().tex);
        pSimPos->setUniform ("uDt", dt);
        pSimPos->setUniform ("uAsp", gl.aspect);
        gl.bindTarget (pos.w()); gl.drawQuad(); pos.swap();
    }

    void draw (VizGL& gl, int w, int h) override
    {
        using namespace juce::gl;
        if (w != tw || h != th || trail.a.fbo == 0)
        {
            gl.freePair (trail); gl.freeTarget (bloomA); gl.freeTarget (bloomB);
            tw = w; th = h;
            bw = juce::jmax (128, w / 4);
            bh = juce::jmax (72, h / 4);
            trail = { gl.makeTarget (tw, th, GL_RGBA16F, GL_HALF_FLOAT, GL_LINEAR, GL_CLAMP_TO_EDGE),
                      gl.makeTarget (tw, th, GL_RGBA16F, GL_HALF_FLOAT, GL_LINEAR, GL_CLAMP_TO_EDGE) };
            bloomA = gl.makeTarget (bw, bh, GL_RGBA16F, GL_HALF_FLOAT, GL_LINEAR, GL_CLAMP_TO_EDGE);
            bloomB = gl.makeTarget (bw, bh, GL_RGBA16F, GL_HALF_FLOAT, GL_LINEAR, GL_CLAMP_TO_EDGE);
        }

        const float fade = (formB == 2 || formB == 4 || formB == 9) ? 0.90f : (formB == 6 || formB == 8 ? 0.85f : 0.81f);
        pFade->use();
        gl.bindTex (*pFade, "uTr", 0, trail.r().tex);
        pFade->setUniform ("uFade", fade);
        gl.bindTarget (trail.w()); gl.drawQuad(); trail.swap();

        const auto& a = gl.audio;
        gl.bindTarget (trail.r());
        glEnable (GL_BLEND);
        glBlendFunc (GL_ONE, GL_ONE);
        glEnable (0x8642); // GL_VERTEX_PROGRAM_POINT_SIZE (Core 3.2 safe; never enable GL_POINT_SPRITE)
        pPoints->use();
        gl.bindTex (*pPoints, "uPos", 0, pos.r().tex);
        gl.bindTex (*pPoints, "uVel", 1, vel.r().tex);
        pPoints->setUniform ("uSide", (GLfloat) side);
        pPoints->setUniform ("uAsp", gl.aspect);
        pPoints->setUniform ("uPx", (float) th / 720.0f);
        pPoints->setUniform ("uHigh", a.high);
        pPoints->setUniform ("uSnare", a.snareEnv);
        pPoints->setUniform ("uKick", a.kickEnv);
        pPoints->setUniform ("uP0", gl.pal[0][0], gl.pal[0][1], gl.pal[0][2]);
        pPoints->setUniform ("uP1", gl.pal[1][0], gl.pal[1][1], gl.pal[1][2]);
        pPoints->setUniform ("uP2", gl.pal[2][0], gl.pal[2][1], gl.pal[2][2]);
        pPoints->setUniform ("uP3", gl.pal[3][0], gl.pal[3][1], gl.pal[3][2]);
        glDrawArrays (GL_POINTS, 0, side * side);
        glDisable (GL_BLEND);

        pBloom->use();
        gl.bindTex (*pBloom, "uS", 0, trail.r().tex);
        pBloom->setUniform ("uTx", 1.0f / (float) tw, 1.0f / (float) th);
        gl.setFrameUniforms (*pBloom, bw, bh);
        gl.bindTarget (bloomA); gl.drawQuad();

        gl.blurBloom (bloomA, bloomB, 1.65f);

        gl.bindScreen (w, h);
        pComp->use();
        gl.bindTex (*pComp, "uTr", 0, trail.r().tex);
        gl.bindTex (*pComp, "uBloom", 1, bloomA.tex);
        pComp->setUniform ("uLev", a.level);
        pComp->setUniform ("uHit", a.hitEnv);
        pComp->setUniform ("uRise", a.rise);
        pComp->setUniform ("uAsp", gl.aspect);
        gl.setFrameUniforms (*pComp, w, h);
        gl.drawQuad();
    }

private:
    struct FormSeed { float k = 6.0f, m = 6.0f, n1 = 1.0f, n2 = 1.0f, n3 = 1.0f, norm = 1.0f, seed = 0.0f, hueShift = 0.0f; };
    static FormSeed makeParams (juce::Random& r)
    {
        FormSeed f;
        static const float petals[] { 5.0f, 6.0f, 7.0f, 8.0f, 10.0f, 12.0f };
        static const float ms[] { 3.0f, 4.0f, 5.0f, 6.0f, 7.0f, 8.0f, 12.0f };
        f.k = petals[r.nextInt (6)];
        f.m = ms[r.nextInt (7)];
        f.n1 = 0.35f + r.nextFloat() * 1.6f;
        f.n2 = 0.35f + r.nextFloat() * 2.1f;
        f.n3 = 0.35f + r.nextFloat() * 2.1f;
        f.seed = r.nextFloat() * 6.2831853f;
        f.hueShift = r.nextFloat();
        float mx = 1.0e-3f;
        for (int i = 0; i < 128; ++i)
        {
            const float th = 6.2831853f * (float) i / 128.0f;
            const float a = std::pow (std::abs (std::cos (f.m * th * 0.25f)), f.n2);
            const float b = std::pow (std::abs (std::sin (f.m * th * 0.25f)), f.n3);
            mx = juce::jmax (mx, juce::jmin (4.0f, std::pow (a + b + 1.0e-6f, -1.0f / f.n1)));
        }
        f.norm = 1.0f / mx;
        return f;
    }

    int side = 512, formA = 0, formB = 0, tw = 0, th = 0, bw = 0, bh = 0;
    float t = 0.0f, morph = 1.0f;
    FormSeed curSeed, nxtSeed;
    juce::Random rngLocal { 4321 };
    VizTarget seedTex, bloomA, bloomB;
    VizPair pos, vel, trail;
    std::unique_ptr<juce::OpenGLShaderProgram> pSimVel, pSimPos, pFade, pPoints, pBloom, pComp;
};

//==============================================================================
// World 2: Ink Bloom (MacCormack Navier-Stokes 4K Fluid + 4 flow sub-modes)
//==============================================================================
class InkWorld : public VizWorld
{
public:
    bool create (VizGL& gl) override
    {
        using namespace juce::gl;
        GLint maxTex = 4096;
        glGetIntegerv (GL_MAX_TEXTURE_SIZE, &maxTex);
        const int targetDW = gl.quality == VizQuality::Standalone4K ? 2048 : 1536;
        DW = juce::jlimit (1024, juce::jmin (2048, (int) maxTex), targetDW);
        DH = juce::jmax (384, (int) std::round ((float) DW / gl.aspect));
        SW = DW >= 1920 ? 512 : 384;
        SH = juce::jmax (96, (int) std::round ((float) SW / gl.aspect));
        BW = juce::jmax (192, DW / 4);
        BH = juce::jmax (108, DH / 4);

        auto half = [&] (int w, int h) { return VizPair { gl.makeTarget (w, h, GL_RGBA16F, GL_HALF_FLOAT, GL_LINEAR, GL_CLAMP_TO_EDGE),
                                                          gl.makeTarget (w, h, GL_RGBA16F, GL_HALF_FLOAT, GL_LINEAR, GL_CLAMP_TO_EDGE) }; };
        vel = half (SW, SH); prs = half (SW, SH); dye = half (DW, DH);
        div = gl.makeTarget (SW, SH, GL_RGBA16F, GL_HALF_FLOAT, GL_LINEAR, GL_CLAMP_TO_EDGE);
        curl = gl.makeTarget (SW, SH, GL_RGBA16F, GL_HALF_FLOAT, GL_LINEAR, GL_CLAMP_TO_EDGE);
        dyeTmp1 = gl.makeTarget (DW, DH, GL_RGBA16F, GL_HALF_FLOAT, GL_LINEAR, GL_CLAMP_TO_EDGE);
        dyeTmp2 = gl.makeTarget (DW, DH, GL_RGBA16F, GL_HALF_FLOAT, GL_LINEAR, GL_CLAMP_TO_EDGE);
        bloomA  = gl.makeTarget (BW, BH, GL_RGBA16F, GL_HALF_FLOAT, GL_LINEAR, GL_CLAMP_TO_EDGE);
        bloomB  = gl.makeTarget (BW, BH, GL_RGBA16F, GL_HALF_FLOAT, GL_LINEAR, GL_CLAMP_TO_EDGE);

        const auto H = gl.head();
        pSplat = gl.compile (H + R"(uniform sampler2D uT; uniform vec2 uPt; uniform vec3 uCol; uniform float uR, uAsp, uReplace;
            void main(){
              vec2 p = vUv - uPt; p.x *= uAsp;
              float g = exp(-dot(p, p) / max(uR, 1e-6));
              vec3 old = texture(uT, vUv).rgb;
              vec3 v = uReplace > 0.001
                     ? mix(old, mix(old * 0.35, uCol, 0.88), clamp(g * uReplace, 0.0, 1.0))
                     : (old + g * uCol);
              if (any(isnan(v)) || any(isinf(v))) v = vec3(0.0);
              o = vec4(v, 1.0);
            })");
        pAdv = gl.compile (H + R"(uniform sampler2D uV, uS; uniform vec2 uTx; uniform float uDt, uDiss;
            void main(){
              vec2 c = clamp(vUv - uDt * texture(uV, vUv).xy * uTx, vec2(0.0005), vec2(0.9995));
              vec3 v = texture(uS, c).rgb / (1.0 + max(0.0, uDiss * abs(uDt)));
              if (any(isnan(v)) || any(isinf(v))) v = vec3(0.0);
              o = vec4(clamp(v, -2000.0, 2000.0), 1.0);
            })");
        pMac = gl.compile (H + R"(uniform sampler2D uV, uPhiN, uPhiHat, uPhiHatN; uniform vec2 uVelTx, uSrcTx; uniform float uDt, uDiss;
            void main(){
              vec2 p = clamp(vUv - uDt * texture(uV, vUv).xy * uVelTx, uSrcTx * 0.5, 1.0 - uSrcTx * 0.5);
              vec2 st = p / uSrcTx - 0.5;
              vec2 base = (floor(st) + 0.5) * uSrcTx;
              vec3 n00 = texture(uPhiN, base).rgb;
              vec3 n10 = texture(uPhiN, base + vec2(uSrcTx.x, 0.0)).rgb;
              vec3 n01 = texture(uPhiN, base + vec2(0.0, uSrcTx.y)).rgb;
              vec3 n11 = texture(uPhiN, base + uSrcTx).rgb;
              vec3 mn = min(min(n00, n10), min(n01, n11));
              vec3 mx = max(max(n00, n10), max(n01, n11));
              vec3 res = texture(uPhiHat, vUv).rgb + 0.5 * (texture(uPhiN, vUv).rgb - texture(uPhiHatN, vUv).rgb);
              res = clamp(res, mn, mx);
              res = max(vec3(0.0), res) / (1.0 + max(0.0, uDiss * uDt));
              if (any(isnan(res)) || any(isinf(res))) res = vec3(0.0);
              o = vec4(clamp(res, 0.0, 2.5), 1.0);
            })");
        pCurl = gl.compile (H + R"(uniform sampler2D uV; uniform vec2 uTx;
            void main(){ float L=texture(uV,vUv-vec2(uTx.x,0.)).y, R=texture(uV,vUv+vec2(uTx.x,0.)).y, T=texture(uV,vUv+vec2(0.,uTx.y)).x, B=texture(uV,vUv-vec2(0.,uTx.y)).x;
              o = vec4(0.5*(R-L-T+B),0.,0.,1.); })");
        pVort = gl.compile (H + R"(uniform sampler2D uV, uC; uniform vec2 uTx; uniform float uCurl, uDt, uT, uAmbient;
            void main(){
              float L=texture(uC,vUv-vec2(uTx.x,0.)).x, R=texture(uC,vUv+vec2(uTx.x,0.)).x, T=texture(uC,vUv+vec2(0.,uTx.y)).x, B=texture(uC,vUv-vec2(0.,uTx.y)).x, C=texture(uC,vUv).x;
              vec2 f = 0.5*vec2(abs(T)-abs(B), abs(R)-abs(L)); f /= length(f)+1e-4; f *= uCurl*C; f.y *= -1.0;
              vec2 np = vUv * vec2(3.6, 2.2) + vec2(uT * 0.04, -uT * 0.03);
              float eps = 0.02;
              vec2 cn = vec2(n2(np + vec2(0.0, eps)) - n2(np - vec2(0.0, eps)),
                            -(n2(np + vec2(eps, 0.0)) - n2(np - vec2(eps, 0.0)))) / (2.0 * eps);
              vec2 v = texture(uV, vUv).xy + (f + cn * uAmbient) * uDt;
              if (any(isnan(v)) || any(isinf(v))) v = vec2(0.0);
              o = vec4(clamp(v, -2000.0, 2000.0), 0.0, 1.0);
            })");
        pDiv = gl.compile (H + R"(uniform sampler2D uV; uniform vec2 uTx;
            void main(){ float L=texture(uV,vUv-vec2(uTx.x,0.)).x, R=texture(uV,vUv+vec2(uTx.x,0.)).x, T=texture(uV,vUv+vec2(0.,uTx.y)).y, B=texture(uV,vUv-vec2(0.,uTx.y)).y;
              vec2 C = texture(uV,vUv).xy;
              if (vUv.x-uTx.x < 0.) L = -C.x; if (vUv.x+uTx.x > 1.) R = -C.x; if (vUv.y+uTx.y > 1.) T = -C.y; if (vUv.y-uTx.y < 0.) B = -C.y;
              o = vec4(0.5*(R-L+T-B),0.,0.,1.); })");
        pScale = gl.compile (H + R"(uniform sampler2D uT; uniform float uK; void main(){ o = vec4(texture(uT,vUv).rgb*uK, 1.0); })");
        pJac = gl.compile (H + R"(uniform sampler2D uP, uD; uniform vec2 uTx;
            void main(){ float L=texture(uP,vUv-vec2(uTx.x,0.)).x, R=texture(uP,vUv+vec2(uTx.x,0.)).x, T=texture(uP,vUv+vec2(0.,uTx.y)).x, B=texture(uP,vUv-vec2(0.,uTx.y)).x;
              float p = (L+R+B+T-texture(uD,vUv).x)*0.25; if (isnan(p) || isinf(p)) p = 0.0; o = vec4(clamp(p,-10000.0,10000.0),0.,0.,1.); })");
        pGrad = gl.compile (H + R"(uniform sampler2D uP, uV; uniform vec2 uTx;
            void main(){ float L=texture(uP,vUv-vec2(uTx.x,0.)).x, R=texture(uP,vUv+vec2(uTx.x,0.)).x, T=texture(uP,vUv+vec2(0.,uTx.y)).x, B=texture(uP,vUv-vec2(0.,uTx.y)).x;
              vec2 v = texture(uV,vUv).xy - vec2(R-L, T-B); if (any(isnan(v)) || any(isinf(v))) v = vec2(0.0);
              o = vec4(clamp(v, -2000.0, 2000.0), 0., 1.); })");
        pBloom = gl.compile (H + R"(uniform sampler2D uD; uniform vec2 uTx;
            void main(){
              vec3 c = 0.25 * (
                texture(uD, vUv + vec2(-uTx.x, -uTx.y)).rgb +
                texture(uD, vUv + vec2( uTx.x, -uTx.y)).rgb +
                texture(uD, vUv + vec2(-uTx.x,  uTx.y)).rgb +
                texture(uD, vUv + vec2( uTx.x,  uTx.y)).rgb);
              float l = dot(max(c, vec3(0.0)), vec3(0.2126, 0.7152, 0.0722));
              vec3 g = max(c, vec3(0.0)) * smoothstep(0.55, 1.35, l);
              if (any(isnan(g)) || any(isinf(g))) g = vec3(0.0);
              o = vec4(clamp(g, 0.0, 3.0), 1.0);
            })");
        pShow = gl.compile (H + R"(uniform sampler2D uD, uB, uAudio; uniform vec2 uTx; uniform float uT, uLev, uHit, uRise, uAsp;
            float lumOf(vec3 x){ return dot(max(x, vec3(0.0)), vec3(0.2126, 0.7152, 0.0722)); }
            float hAt(vec2 uv){ return log(1.0 + lumOf(texture(uD, uv).rgb) * 2.4); }
            void main(){
              vec3 c0 = max(texture(uD, vUv).rgb, vec3(0.0));
              vec3 cRing = 0.25 * (
                max(texture(uD, vUv + vec2(-uTx.x, -uTx.y)).rgb, vec3(0.0)) +
                max(texture(uD, vUv + vec2( uTx.x, -uTx.y)).rgb, vec3(0.0)) +
                max(texture(uD, vUv + vec2(-uTx.x,  uTx.y)).rgb, vec3(0.0)) +
                max(texture(uD, vUv + vec2( uTx.x,  uTx.y)).rgb, vec3(0.0)));
              vec3 c = max(c0 + (c0 - cRing) * 0.22, vec3(0.0));
              vec2 s1 = uTx, s2 = uTx * 3.0;
              float hTL = hAt(vUv + vec2(-s1.x,  s1.y)), hT = hAt(vUv + vec2(0.0,  s1.y)), hTR = hAt(vUv + vec2( s1.x,  s1.y));
              float hL  = hAt(vUv + vec2(-s1.x,  0.0)),                                      hR  = hAt(vUv + vec2( s1.x,  0.0));
              float hBL = hAt(vUv + vec2(-s1.x, -s1.y)), hB = hAt(vUv + vec2(0.0, -s1.y)), hBR = hAt(vUv + vec2( s1.x, -s1.y));
              vec2 g1 = vec2((hTR + 2.0*hR + hBR) - (hTL + 2.0*hL + hBL),
                             (hTL + 2.0*hT + hTR) - (hBL + 2.0*hB + hBR)) * 0.25;
              vec2 g2 = vec2(hAt(vUv + vec2(s2.x, 0.0)) - hAt(vUv - vec2(s2.x, 0.0)),
                             hAt(vUv + vec2(0.0, s2.y)) - hAt(vUv - vec2(0.0, s2.y))) * 0.5;
              vec2 grad = g1 * 0.62 + g2 * 0.38;
              vec3 n = normalize(vec3(-grad.x * 3.8, -grad.y * 3.8, 0.34));

              vec3 L1 = normalize(vec3(-0.46, 0.58, 0.67));
              vec3 L2 = normalize(vec3( 0.62, -0.42, 0.56));
              vec3 H1 = normalize(L1 + vec3(0.0, 0.0, 1.0));
              vec3 H2 = normalize(L2 + vec3(0.0, 0.0, 1.0));
              float dif1 = max(dot(n, L1), 0.0);
              float dif2 = max(dot(n, L2), 0.0);
              float sp1 = pow(max(dot(n, H1), 0.0), 108.0);
              float sat = pow(max(dot(n, H1), 0.0), 18.0);
              float sp2 = pow(max(dot(n, H2), 0.0), 42.0);

              float lum = lumOf(c);
              float mappedLum = 1.0 - exp(-lum * 1.35);
              vec3 chroma = c / (lum + 1e-4);
              vec3 ink = chroma * mappedLum;
              float inkLum = lumOf(ink);
              ink = mix(vec3(inkLum), ink, 0.88);
              ink = mix(ink, vec3(inkLum), smoothstep(0.55, 1.25, lum) * 0.22);

              float m = clamp(1.0 - exp(-lum * 2.2), 0.0, 1.0);
              float wetMask = smoothstep(0.04, 0.35, m);
              vec3 rimTint = mix(uP1, uP2, 0.5);
              vec3 lit = ink * (0.28 + 0.54 * dif1 + 0.14 * dif2 * mix(vec3(1.0), uP1, 0.35));
              lit += vec3(1.0, 0.97, 0.94) * sp1 * 0.32 * wetMask;
              lit += mix(ink, vec3(1.0), 0.4) * sat * 0.05 * wetMask;
              lit += mix(rimTint, vec3(1.0), 0.25) * sp2 * 0.14 * wetMask;

              float edge = smoothstep(0.02, 0.16, m) * (1.0 - smoothstep(0.16, 0.65, m));
              float ridge = smoothstep(0.15, 0.75, length(n.xy)) * smoothstep(0.06, 0.35, m);
              float spBand = texture(uAudio, vec2(clamp(m, 0.02, 0.98), 0.25)).r;
              vec3 irid = 0.5 + 0.5 * cos(6.28318 * (vec3(0.0, 0.33, 0.67) + m * 2.2 + length(n.xy) * 0.4 + uT * 0.025 + spBand * 0.18));
              lit += mix(irid, rimTint, 0.35) * ((edge * 0.045 + ridge * 0.03) * (0.85 + 0.75 * spBand));

              vec2 q = vUv - 0.5; q.x *= uAsp * 0.85;
              float glowEnv = exp(-dot(q, q) * 2.6);
              vec3 bg = vec3(0.012, 0.013, 0.022) + mix(uP3, uP0, 0.35) * 0.065 * glowEnv * (0.45 + 0.65 * uLev + 0.45 * uHit + 0.35 * uRise);
              vec3 col = bg * (1.0 - m * 0.92) + lit;
              col += texture(uB, vUv).rgb * (0.14 + 0.08 * uLev + 0.10 * uHit + 0.06 * uRise);
              col *= 1.0 - dot(q, q) * 0.28;
              col = (col * (2.51 * col + 0.03)) / (col * (2.43 * col + 0.59) + 0.14);
              o = vec4(frameMask(clamp(col, 0.0, 1.0), vUv), 1.0);
            })");

        poured = false;
        return pSplat && pAdv && pMac && pCurl && pVort && pDiv && pScale && pJac && pGrad && pBloom && pShow;
    }

    void release (VizGL& gl) override
    {
        pSplat.reset(); pAdv.reset(); pMac.reset(); pCurl.reset(); pVort.reset();
        pDiv.reset(); pScale.reset(); pJac.reset(); pGrad.reset(); pBloom.reset(); pShow.reset();
        gl.freePair (vel); gl.freePair (prs); gl.freePair (dye);
        gl.freeTarget (div); gl.freeTarget (curl);
        gl.freeTarget (dyeTmp1); gl.freeTarget (dyeTmp2);
        gl.freeTarget (bloomA); gl.freeTarget (bloomB);
    }

    void setSubMode (int idx, bool immediate) override
    {
        subMode = juce::jlimit (0, 3, idx);
        if (! immediate) needPour = true;
    }
    int getSubMode() const override { return subMode; }
    int numSubModes() const override { return 4; }

    void step (VizGL& gl, float realDt, const std::vector<VizDrag>& drags) override
    {
        const float dt = juce::jmin (realDt, 1.0f / 30.0f) * 0.55f;
        const float dtNorm = juce::jlimit (0.2f, 2.5f, realDt * 60.0f);
        const float velScale = (float) SW / 256.0f;
        t += dt;
        if (! poured) { poured = true; pourBurst (gl); pourBurst (gl); }
        if (needPour) { needPour = false; pourBurst (gl); }

        const auto& a = gl.audio;
        const float tx[2] { 1.0f / (float) SW, 1.0f / (float) SH };

        const float repPrimary = 1.0f - std::pow (1.0f - 0.48f, dtNorm);
        const float streamMult = subMode == 1 ? 1.25f : (subMode == 3 ? 0.85f : 1.0f);
        for (int i = 0; i < 2; ++i)
        {
            const float fi = (float) i;
            const float ph = t * (0.22f + 0.04f * fi) + fi * 3.14159f + a.lfo1 * 0.45f;
            const float x = juce::jlimit (0.08f, 0.92f, 0.5f + 0.34f * std::sin (ph));
            const float y = juce::jlimit (0.12f, 0.88f, 0.5f + 0.28f * std::sin (ph * (subMode == 0 ? 1.5f : 2.0f) + 0.6f * fi));
            const float dx = 0.34f * std::cos (ph);
            const float dy = 0.56f * std::cos (ph * 2.0f + 0.6f * fi);
            const float len = std::sqrt (dx * dx + dy * dy) + 1e-4f;
            const float sw = std::sin (t * 0.45f + fi * 1.9f) * (subMode == 0 ? 0.85f : 0.45f);
            const float F = (95.0f + 220.0f * a.sub + 180.0f * a.bass + 140.0f * a.rise) * velScale * streamMult;
            splat (gl, vel, x, y, (dx / len - dy / len * sw) * F, (dy / len + dx / len * sw) * F, 0.0f, 0.0038f * (1.0f + 0.65f * a.bass));
            const float amt = (0.42f + 0.28f * a.bass + 0.12f * a.mid + 0.14f * a.rise) * (subMode == 2 ? 1.1f : 1.0f);
            dyeSplat (gl, x, y, (i * 2 + (int) (t * 0.06f)) & 3, amt, (subMode == 3 ? 0.0022f : 0.0014f) * (1.0f + 0.6f * a.bass), repPrimary);
        }

        const float repFiligree = 1.0f - std::pow (1.0f - 0.55f, dtNorm);
        for (int i = 0; i < 2; ++i)
        {
            const float fi = (float) i;
            const float ang = -t * (0.18f + 0.05f * fi) + fi * 3.14159f + std::cos (t * 0.11f + fi) * 0.55f - a.lfo2 * 0.4f;
            const float r = 0.16f + 0.09f * std::sin (t * 0.23f + fi * 2.1f);
            const float x = juce::jlimit (0.08f, 0.92f, 0.5f + std::cos (ang) * r / gl.aspect * 1.35f);
            const float y = juce::jlimit (0.12f, 0.88f, 0.5f + std::sin (ang) * r);
            const float F = (75.0f + 210.0f * a.mid + 110.0f * a.bass + 95.0f * a.rise) * velScale;
            splat (gl, vel, x, y, std::sin (ang) * F, -std::cos (ang) * F, 0.0f, 0.0020f * (1.0f + 0.5f * a.mid));
            const float amt = 0.36f + 0.24f * a.mid + 0.16f * a.bass + 0.12f * a.rise;
            dyeSplat (gl, x, y, (1 + i * 2 + (int) (t * 0.08f)) & 3, amt, 0.00065f * (1.0f + 0.5f * a.mid), repFiligree);
        }

        for (const auto& d : drags)
        {
            const float vx = juce::jlimit (-900.0f * velScale, 900.0f * velScale, d.dx * (float) SW * 18.0f);
            const float vy = juce::jlimit (-900.0f * velScale, 900.0f * velScale, d.dy * (float) SH * 18.0f);
            splat (gl, vel, d.x, d.y, vx, vy, 0.0f, 0.0026f);
            dyeSplat (gl, d.x, d.y, (int) (t * 0.35f) & 3, 0.62f, 0.00085f, 0.52f);
        }

        if (a.kickHit > 0.05f)
        {
            const float off = gl.rng.nextFloat() * 6.2832f;
            for (int k = 0; k < 10; ++k)
            {
                const float ang = off + (float) k / 10.0f * 6.2832f;
                const float x = 0.5f + std::cos (ang) * 0.032f / gl.aspect, y = 0.5f + std::sin (ang) * 0.032f;
                const float twist = ang + 0.42f;
                const float spd = 680.0f * a.kickHit * velScale;
                splat (gl, vel, x, y, std::cos (twist) * spd, std::sin (twist) * spd, 0.0f, 0.0012f);
                dyeSplat (gl, x, y, k, 0.52f * a.kickHit, 0.00075f, 0.56f);
            }
        }

        if (a.snareHit > 0.05f || gl.rng.nextFloat() < a.high * 0.22f * dtNorm)
        {
            const int count = a.snareHit > 0.05f ? 3 : 1;
            for (int s = 0; s < count; ++s)
            {
                const float x = 0.12f + gl.rng.nextFloat() * 0.76f, y = 0.12f + gl.rng.nextFloat() * 0.76f;
                const float ang = gl.rng.nextFloat() * 6.2832f;
                const float amp = juce::jmax (a.high, a.snareHit);
                const float spd = 200.0f * amp * velScale;
                splat (gl, vel, x, y, std::cos (ang) * spd, std::sin (ang) * spd, 0.0f, 0.0009f);
                const auto& hc = gl.pal[(int) (gl.rng.nextFloat() * 4.0f) & 3];
                splat (gl, dye, x, y, (hc[0] * 0.82f + 0.18f) * 0.52f * amp,
                                      (hc[1] * 0.82f + 0.18f) * 0.52f * amp,
                                      (hc[2] * 0.82f + 0.18f) * 0.52f * amp, 0.00032f, 0.45f);
            }
        }

        auto pass = [&] (juce::OpenGLShaderProgram& p, VizTarget& out)
        {
            p.setUniform ("uTx", tx[0], tx[1]);
            gl.bindTarget (out); gl.drawQuad();
        };
        pCurl->use(); gl.bindTex (*pCurl, "uV", 0, vel.r().tex); pass (*pCurl, curl);
        pVort->use(); gl.bindTex (*pVort, "uV", 0, vel.r().tex); gl.bindTex (*pVort, "uC", 1, curl.tex);
        const float curlBoost = subMode == 0 ? 1.45f : (subMode == 3 ? 0.65f : 1.0f);
        pVort->setUniform ("uCurl", (4.5f + 10.5f * a.mid + 4.0f * a.rise) * curlBoost);
        pVort->setUniform ("uDt", dt);
        pVort->setUniform ("uT", t);
        pVort->setUniform ("uAmbient", velScale * (5.0f + 9.0f * a.rise));
        pass (*pVort, vel.w()); vel.swap();

        pDiv->use(); gl.bindTex (*pDiv, "uV", 0, vel.r().tex); pass (*pDiv, div);
        pScale->use(); gl.bindTex (*pScale, "uT", 0, prs.r().tex); pScale->setUniform ("uK", 0.85f); gl.bindTarget (prs.w()); gl.drawQuad(); prs.swap();
        pJac->use();
        for (int i = 0; i < 28; ++i)
        {
            gl.bindTex (*pJac, "uP", 0, prs.r().tex); gl.bindTex (*pJac, "uD", 1, div.tex);
            pass (*pJac, prs.w()); prs.swap();
        }
        pGrad->use(); gl.bindTex (*pGrad, "uP", 0, prs.r().tex); gl.bindTex (*pGrad, "uV", 1, vel.r().tex); pass (*pGrad, vel.w()); vel.swap();

        pAdv->use();
        gl.bindTex (*pAdv, "uV", 0, vel.r().tex); gl.bindTex (*pAdv, "uS", 1, vel.r().tex);
        pAdv->setUniform ("uDt", dt); pAdv->setUniform ("uDiss", 0.22f); pass (*pAdv, vel.w()); vel.swap();

        gl.bindTex (*pAdv, "uV", 0, vel.r().tex); gl.bindTex (*pAdv, "uS", 1, dye.r().tex);
        pAdv->setUniform ("uDt", dt); pAdv->setUniform ("uDiss", 0.0f); pass (*pAdv, dyeTmp1);
        gl.bindTex (*pAdv, "uV", 0, vel.r().tex); gl.bindTex (*pAdv, "uS", 1, dyeTmp1.tex);
        pAdv->setUniform ("uDt", -dt); pAdv->setUniform ("uDiss", 0.0f); pass (*pAdv, dyeTmp2);

        pMac->use();
        gl.bindTex (*pMac, "uV", 0, vel.r().tex);
        gl.bindTex (*pMac, "uPhiN", 1, dye.r().tex);
        gl.bindTex (*pMac, "uPhiHat", 2, dyeTmp1.tex);
        gl.bindTex (*pMac, "uPhiHatN", 3, dyeTmp2.tex);
        pMac->setUniform ("uVelTx", tx[0], tx[1]);
        pMac->setUniform ("uSrcTx", 1.0f / (float) DW, 1.0f / (float) DH);
        pMac->setUniform ("uDt", dt);
        pMac->setUniform ("uDiss", 0.18f + 0.14f * (1.0f - a.level));
        gl.bindTarget (dye.w()); gl.drawQuad(); dye.swap();
    }

    void draw (VizGL& gl, int w, int h) override
    {
        pBloom->use();
        gl.bindTex (*pBloom, "uD", 0, dye.r().tex);
        pBloom->setUniform ("uTx", 1.0f / (float) DW, 1.0f / (float) DH);
        gl.bindTarget (bloomA); gl.drawQuad();

        gl.blurBloom (bloomA, bloomB, 1.65f);

        gl.bindScreen (w, h);
        const auto& a = gl.audio;
        pShow->use();
        gl.bindTex (*pShow, "uD", 0, dye.r().tex);
        gl.bindTex (*pShow, "uB", 1, bloomA.tex);
        gl.bindTex (*pShow, "uAudio", 2, gl.audioTex);
        pShow->setUniform ("uTx", 1.0f / (float) DW, 1.0f / (float) DH);
        pShow->setUniform ("uT", t);
        pShow->setUniform ("uLev", a.level);
        pShow->setUniform ("uHit", a.hitEnv);
        pShow->setUniform ("uRise", a.rise);
        pShow->setUniform ("uAsp", gl.aspect);
        gl.setFrameUniforms (*pShow, w, h);
        gl.drawQuad();
    }

private:
    void splat (VizGL& gl, VizPair& T, float x, float y, float r, float g, float b, float radius, float replace = 0.0f)
    {
        pSplat->use();
        gl.bindTex (*pSplat, "uT", 0, T.r().tex);
        pSplat->setUniform ("uPt", x, y);
        pSplat->setUniform ("uCol", r, g, b);
        pSplat->setUniform ("uR", radius);
        pSplat->setUniform ("uAsp", gl.aspect);
        pSplat->setUniform ("uReplace", replace);
        gl.bindTarget (T.w()); gl.drawQuad(); T.swap();
    }
    void dyeSplat (VizGL& gl, float x, float y, int colour, float amount, float radius, float replace = 0.0f)
    {
        const auto& c = gl.pal[colour & 3];
        splat (gl, dye, x, y, c[0] * amount, c[1] * amount, c[2] * amount, radius, replace);
    }
    void pourBurst (VizGL& gl)
    {
        const float velScale = (float) SW / 256.0f;
        for (int i = 0; i < 6; ++i)
        {
            const float x = 0.15f + 0.70f * ((float) i + 0.25f + 0.5f * gl.rng.nextFloat()) / 6.0f;
            const float y = 0.22f + gl.rng.nextFloat() * 0.56f;
            const float a = gl.rng.nextFloat() * 6.2832f;
            const float spd = (240.0f + 120.0f * gl.rng.nextFloat()) * velScale;
            splat (gl, vel, x, y, std::cos (a) * spd, std::sin (a) * spd, 0.0f, 0.0045f);
            dyeSplat (gl, x, y, i, 0.65f, 0.0024f, 0.55f);
            splat (gl, dye, x + std::cos (a) * 0.014f, y + std::sin (a) * 0.014f,
                   0.55f * gl.pal[(i + 2) & 3][0] + 0.10f,
                   0.55f * gl.pal[(i + 2) & 3][1] + 0.10f,
                   0.55f * gl.pal[(i + 2) & 3][2] + 0.10f, 0.00055f, 0.50f);
        }
    }

    int SW = 384, SH = 216, DW = 1536, DH = 864, BW = 384, BH = 216, subMode = 0;
    VizPair vel, prs, dye;
    VizTarget div, curl, dyeTmp1, dyeTmp2, bloomA, bloomB;
    bool poured = false, needPour = false;
    std::unique_ptr<juce::OpenGLShaderProgram> pSplat, pAdv, pMac, pCurl, pVort, pDiv, pScale, pJac, pGrad, pBloom, pShow;
    float t = 0.0f;
};

//==============================================================================
// World 3: Mycelium (4K 3-Colony Physarum Slime Mould + Synaptic Bloom)
//==============================================================================
class MyceliumWorld : public VizWorld
{
public:
    bool create (VizGL& gl) override
    {
        using namespace juce::gl;
        GLint maxTex = 4096;
        glGetIntegerv (GL_MAX_TEXTURE_SIZE, &maxTex);
        side = gl.quality == VizQuality::Standalone4K ? 448 : 320;
        TW = juce::jmin ((int) maxTex, side >= 400 ? 2048 : 1536);
        TH = juce::jmax (384, (int) std::round ((float) TW / gl.aspect));
        BW = juce::jmax (192, TW / 4);
        BH = juce::jmax (108, TH / 4);

        const auto data = seedAgents (gl, layout);
        agents = { gl.makeTarget (side, side, GL_RGBA32F, GL_FLOAT, GL_NEAREST, GL_CLAMP_TO_EDGE, data.data()),
                   gl.makeTarget (side, side, GL_RGBA32F, GL_FLOAT, GL_NEAREST, GL_CLAMP_TO_EDGE, data.data()) };
        trail  = { gl.makeTarget (TW, TH, GL_RGBA16F, GL_HALF_FLOAT, GL_LINEAR, GL_REPEAT),
                   gl.makeTarget (TW, TH, GL_RGBA16F, GL_HALF_FLOAT, GL_LINEAR, GL_REPEAT) };
        bloomA = gl.makeTarget (BW, BH, GL_RGBA16F, GL_HALF_FLOAT, GL_LINEAR, GL_CLAMP_TO_EDGE);
        bloomB = gl.makeTarget (BW, BH, GL_RGBA16F, GL_HALF_FLOAT, GL_LINEAR, GL_CLAMP_TO_EDGE);

        const auto H = gl.head();
        pAgent = gl.compile (H + R"(uniform sampler2D uA, uTr; uniform vec2 uTR; uniform float uT, uSpeed, uSA, uSD, uTurn, uRnd, uAsp, uFlow;
            vec3 maskOf(float s){ return s < 0.5 ? vec3(1.,0.,0.) : (s < 1.5 ? vec3(0.,1.,0.) : vec3(0.,0.,1.)); }
            float sense(vec2 pos, float ang, vec3 m){
              vec3 t = texture(uTr, pos + vec2(cos(ang), sin(ang))*uSD/uTR).rgb;
              return dot(t, m) - 0.55*dot(t, vec3(1.0)-m);
            }
            void main(){
              vec4 ag = texelFetch(uA, ivec2(gl_FragCoord.xy), 0);
              vec2 pos = ag.xy; float ang = ag.z; vec3 m = maskOf(ag.w);
              float F = sense(pos, ang, m), FL = sense(pos, ang+uSA, m), FR = sense(pos, ang-uSA, m);
              float r = hash(pos*1731.0 + vec2(uT, uT*1.3));
              if (F > FL && F > FR) {}
              else if (F < FL && F < FR) ang += (r-0.5)*2.0*uTurn;
              else if (FL > FR) ang += uTurn*(0.7+0.3*r);
              else ang -= uTurn*(0.7+0.3*r);
              ang += (hash(pos*913.0 + uT*2.1)-0.5)*uRnd;
              vec2 c = pos-0.5; c.x *= uAsp;
              ang += sin(atan(c.y, c.x) + 1.5708 - ang)*uFlow;
              pos += vec2(cos(ang), sin(ang))/uTR*uSpeed;
              o = vec4(fract(pos), mod(ang, 6.2831853), ag.w);
            })");
        pDeposit = gl.compile (
            R"(#version 150
            in vec3 vCol; uniform float uDep; out vec4 o;
            void main(){ o = vec4(vCol*uDep, 0.0); })",
            R"(#version 150
            uniform sampler2D uA; uniform float uSide; out vec3 vCol;
            void main(){
              int s = int(uSide); int id = gl_VertexID;
              vec4 ag = texelFetch(uA, ivec2(id % s, id / s), 0);
              gl_Position = vec4(ag.xy*2.0-1.0, 0.0, 1.0);
              vCol = ag.w < 0.5 ? vec3(1.,0.,0.) : (ag.w < 1.5 ? vec3(0.,1.,0.) : vec3(0.,0.,1.));
            })");
        pDiffuse = gl.compile (H + R"(uniform sampler2D uTr; uniform vec2 uTx; uniform float uDecay;
            void main(){ vec3 s = vec3(0.);
              for (int y = -1; y <= 1; y++) for (int x = -1; x <= 1; x++) s += texture(uTr, vUv+vec2(x,y)*uTx).rgb;
              s /= 9.0; vec3 c = texture(uTr,vUv).rgb; o = vec4(min(mix(c, s, 0.36)*uDecay, vec3(48.0)), 1.0); })");
        pNutr = gl.compile (H + R"(uniform sampler2D uTr; uniform vec2 uPt; uniform vec3 uCol; uniform float uR, uAsp;
            void main(){
              vec2 p = vUv - uPt; p.x *= uAsp;
              float g = exp(-dot(p, p) / max(uR, 1e-6));
              o = vec4(min(texture(uTr, vUv).rgb + g * uCol, vec3(48.0)), 1.0);
            })");
        pBloom = gl.compile (H + R"(uniform sampler2D uTr; uniform vec2 uTx;
            void main(){
              vec3 c = 0.25 * (
                texture(uTr, vUv + vec2(-uTx.x, -uTx.y)).rgb +
                texture(uTr, vUv + vec2( uTx.x, -uTx.y)).rgb +
                texture(uTr, vUv + vec2(-uTx.x,  uTx.y)).rgb +
                texture(uTr, vUv + vec2( uTx.x,  uTx.y)).rgb);
              vec3 col = c.r * uP0 + c.g * uP1 + c.b * uP2;
              float l = dot(col, vec3(0.2126, 0.7152, 0.0722));
              vec3 g = col * smoothstep(0.15, 2.2, l) * 0.24;
              o = vec4(clamp(g, 0.0, 4.0), 1.0);
            })");
        pShow = gl.compile (H + R"(uniform sampler2D uTr, uB, uAudio; uniform vec2 uTx; uniform float uT, uLev, uHit, uSnare, uRise, uAsp;
            float lumOf(vec3 x){ return dot(max(x, vec3(0.0)), vec3(0.2126, 0.7152, 0.0722)); }
            float hAt(vec2 uv){ vec3 t = texture(uTr, uv).rgb; return log(1.0 + (t.r + t.g + t.b) * 0.55); }
            void main(){
              vec3 t = texture(uTr, vUv).rgb;
              vec2 s1 = uTx;
              float hTL = hAt(vUv + vec2(-s1.x,  s1.y)), hT = hAt(vUv + vec2(0.0,  s1.y)), hTR = hAt(vUv + vec2( s1.x,  s1.y));
              float hL  = hAt(vUv + vec2(-s1.x,  0.0)),                                      hR  = hAt(vUv + vec2( s1.x,  0.0));
              float hBL = hAt(vUv + vec2(-s1.x, -s1.y)), hB = hAt(vUv + vec2(0.0, -s1.y)), hBR = hAt(vUv + vec2( s1.x, -s1.y));
              vec2 grad = vec2((hTR + 2.0*hR + hBR) - (hTL + 2.0*hL + hBL),
                               (hTL + 2.0*hT + hTR) - (hBL + 2.0*hB + hBR)) * 0.25;
              vec3 n = normalize(vec3(-grad.x * 2.8, -grad.y * 2.8, 0.38));

              vec3 L1 = normalize(vec3(-0.45, 0.60, 0.66));
              vec3 H1 = normalize(L1 + vec3(0.0, 0.0, 1.0));
              float dif = 0.58 + 0.55 * max(dot(n, L1), 0.0);
              float sp  = pow(max(dot(n, H1), 0.0), 72.0);

              vec3 raw = t.r * uP0 + t.g * uP1 + t.b * uP2;
              float gain = 0.22 * (0.9 + 0.85 * uLev + 0.65 * uHit + 0.45 * uRise);
              vec3 scaled = raw * gain;
              float lum = lumOf(scaled);
              float mapped = 1.0 - exp(-lum * 1.45);
              vec3 veins = (scaled / (lum + 1e-4)) * mapped;
              veins = mix(veins, 1.0 - exp(-scaled * 1.35), smoothstep(0.6, 2.0, lum) * 0.45);
              float syn = clamp((min(t.r, t.g) + min(t.g, t.b) + min(t.b, t.r)) * 0.09, 0.0, 1.0);
              float spWave = texture(uAudio, vec2(clamp(mapped, 0.02, 0.98), 0.25)).r;
              vec3 lit = veins * dif + mix(uP3, vec3(1.0), 0.45) * syn * (0.45 + 0.6 * spWave + 0.55 * uSnare)
                       + vec3(0.95, 0.98, 1.0) * sp * 0.36 * smoothstep(0.08, 0.55, mapped);

              vec2 q = vUv - 0.5; q.x *= uAsp * 0.82;
              vec3 bg = vec3(0.012, 0.015, 0.022) + mix(uP3, uP0, 0.4) * 0.075 * exp(-dot(q, q) * 2.5) * (0.45 + 0.85 * uLev + 0.5 * uRise);
              vec3 col = bg + lit + texture(uB, vUv).rgb * (0.55 + 0.35 * uLev + 0.45 * uHit + 0.30 * uRise);
              col *= 1.0 - dot(q, q) * 0.28;
              col = col / (1.0 + col * 0.16);
              o = vec4(frameMask(clamp(col, 0.0, 1.0), vUv), 1.0);
            })");

        return pAgent && pDeposit && pDiffuse && pNutr && pBloom && pShow;
    }

    void release (VizGL& gl) override
    {
        pAgent.reset(); pDeposit.reset(); pDiffuse.reset(); pNutr.reset(); pBloom.reset(); pShow.reset();
        gl.freePair (agents); gl.freePair (trail);
        gl.freeTarget (bloomA); gl.freeTarget (bloomB);
    }

    void setSubMode (int idx, bool immediate) override
    {
        layout = juce::jlimit (0, 3, idx);
        if (! immediate) needReseed = true;
    }
    int getSubMode() const override { return layout; }
    int numSubModes() const override { return 4; }

    void step (VizGL& gl, float dt, const std::vector<VizDrag>& drags) override
    {
        using namespace juce::gl;
        if (needReseed)
        {
            needReseed = false;
            const auto data = seedAgents (gl, layout);
            glBindTexture (GL_TEXTURE_2D, agents.r().tex);
            glTexSubImage2D (GL_TEXTURE_2D, 0, 0, 0, side, side, GL_RGBA, GL_FLOAT, data.data());
            glBindTexture (GL_TEXTURE_2D, 0);
        }

        t += dt;
        const auto& a = gl.audio;
        const int steps = juce::jlimit (1, 4, (int) std::round (dt * 120.0f));
        const int n = side * side;
        const float resScale = (float) TW / 768.0f;

        for (const auto& d : drags)
        {
            pNutr->use();
            gl.bindTex (*pNutr, "uTr", 0, trail.r().tex);
            pNutr->setUniform ("uPt", d.x, d.y);
            const int sp = (int) (t * 0.6f) % 3;
            pNutr->setUniform ("uCol", sp == 0 ? 5.5f : 0.8f, sp == 1 ? 5.5f : 0.8f, sp == 2 ? 5.5f : 0.8f);
            pNutr->setUniform ("uR", 0.0011f);
            pNutr->setUniform ("uAsp", gl.aspect);
            gl.bindTarget (trail.w()); gl.drawQuad(); trail.swap();
        }

        for (int s = 0; s < steps; ++s)
        {
            pAgent->use();
            gl.bindTex (*pAgent, "uA", 0, agents.r().tex);
            gl.bindTex (*pAgent, "uTr", 1, trail.r().tex);
            pAgent->setUniform ("uTR", (GLfloat) TW, (GLfloat) TH);
            pAgent->setUniform ("uT", t + (float) s * 0.37f);
            pAgent->setUniform ("uSpeed", (0.9f + 1.2f * a.sub + 1.0f * a.bass + 2.2f * a.kickEnv + 0.8f * a.rise) * resScale);
            pAgent->setUniform ("uSA", 0.38f + 0.5f * a.mid + 0.12f * a.lfo1);
            pAgent->setUniform ("uSD", (8.0f + 11.0f * a.bass) * resScale);
            pAgent->setUniform ("uTurn", 0.25f + 0.35f * a.mid);
            pAgent->setUniform ("uRnd", 0.05f + 1.3f * a.kickEnv);
            pAgent->setUniform ("uAsp", gl.aspect);
            pAgent->setUniform ("uFlow", 0.015f + 0.05f * a.bass + 0.02f * a.lfo2);
            gl.bindTarget (agents.w()); gl.drawQuad(); agents.swap();

            gl.bindTarget (trail.r());
            glEnable (GL_BLEND);
            glBlendFunc (GL_ONE, GL_ONE);
            pDeposit->use();
            gl.bindTex (*pDeposit, "uA", 0, agents.r().tex);
            pDeposit->setUniform ("uSide", (GLfloat) side);
            pDeposit->setUniform ("uDep", 0.35f + 0.5f * a.level);
            glDrawArrays (GL_POINTS, 0, n);
            glDisable (GL_BLEND);

            pDiffuse->use();
            gl.bindTex (*pDiffuse, "uTr", 0, trail.r().tex);
            pDiffuse->setUniform ("uTx", 1.0f / (float) TW, 1.0f / (float) TH);
            pDiffuse->setUniform ("uDecay", 0.955f - 0.045f * a.high);
            gl.bindTarget (trail.w()); gl.drawQuad(); trail.swap();
        }
    }

    void draw (VizGL& gl, int w, int h) override
    {
        pBloom->use();
        gl.bindTex (*pBloom, "uTr", 0, trail.r().tex);
        pBloom->setUniform ("uTx", 1.0f / (float) TW, 1.0f / (float) TH);
        gl.setFrameUniforms (*pBloom, BW, BH);
        gl.bindTarget (bloomA); gl.drawQuad();

        gl.blurBloom (bloomA, bloomB, 1.65f);

        gl.bindScreen (w, h);
        const auto& a = gl.audio;
        pShow->use();
        gl.bindTex (*pShow, "uTr", 0, trail.r().tex);
        gl.bindTex (*pShow, "uB", 1, bloomA.tex);
        gl.bindTex (*pShow, "uAudio", 2, gl.audioTex);
        pShow->setUniform ("uTx", 1.0f / (float) TW, 1.0f / (float) TH);
        pShow->setUniform ("uT", t);
        pShow->setUniform ("uLev", a.level);
        pShow->setUniform ("uHit", a.hitEnv);
        pShow->setUniform ("uSnare", a.snareEnv);
        pShow->setUniform ("uRise", a.rise);
        pShow->setUniform ("uAsp", gl.aspect);
        gl.setFrameUniforms (*pShow, w, h);
        gl.drawQuad();
    }

private:
    std::vector<float> seedAgents (VizGL& gl, int seedLayout)
    {
        const int n = side * side;
        std::vector<float> d ((size_t) n * 4);
        for (int i = 0; i < n; ++i)
        {
            const int species = i % 3;
            float x, y, ang;
            const float th = gl.rng.nextFloat() * 6.2832f;
            switch (seedLayout)
            {
                case 1:  { const float r = 0.30f + 0.04f * gl.rng.nextFloat(); x = 0.5f + std::cos (th) * r / gl.aspect; y = 0.5f + std::sin (th) * r; ang = th + 3.1416f; break; }
                case 2:  { const float ca = (float) species * 2.094f + 0.5f, r = 0.12f * std::sqrt (gl.rng.nextFloat());
                           x = 0.5f + (std::cos (ca) * 0.25f + std::cos (th) * r) / gl.aspect; y = 0.5f + std::sin (ca) * 0.25f + std::sin (th) * r; ang = gl.rng.nextFloat() * 6.2832f; break; }
                case 3:  { x = gl.rng.nextFloat(); y = gl.rng.nextFloat(); ang = gl.rng.nextFloat() * 6.2832f; break; }
                default: { const float r = 0.32f * std::sqrt (gl.rng.nextFloat()); x = 0.5f + std::cos (th) * r / gl.aspect; y = 0.5f + std::sin (th) * r;
                           ang = th + (gl.rng.nextBool() ? 0.0f : 3.1416f); break; }
            }
            d[(size_t) i * 4] = x; d[(size_t) i * 4 + 1] = y; d[(size_t) i * 4 + 2] = ang; d[(size_t) i * 4 + 3] = (float) species;
        }
        return d;
    }

    int side = 320, TW = 1536, TH = 864, BW = 384, BH = 216, layout = 0;
    bool needReseed = false;
    VizPair agents, trail;
    VizTarget bloomA, bloomB;
    std::unique_ptr<juce::OpenGLShaderProgram> pAgent, pDeposit, pDiffuse, pNutr, pBloom, pShow;
    float t = 0.0f;
};

//==============================================================================
// World 4: Abyssal Biolume (4K 3D Volumetric Translucent Glass Sea Flora)
//==============================================================================
class BiolumeWorld : public VizWorld
{
public:
    bool create (VizGL& gl) override
    {
        const auto H = gl.head();
        pRay = gl.compile (H + R"(uniform sampler2D uAudio; uniform vec2 uResRender;
            uniform float uT, uSub, uBass, uMid, uHigh, uLev, uKick, uSnare, uRise, uLfo1, uLfo2, uYaw, uPitch, uDist, uSwayX, uSwayY, uMorph;
            uniform int uSpA, uSpB;

            mat2 rot(float a){ float c = cos(a), s = sin(a); return mat2(c, -s, s, c); }
            float smin(float a, float b, float k){ float h = clamp(0.5 + 0.5 * (b - a) / k, 0.0, 1.0); return mix(b, a, h) - k * h * (1.0 - h); }
            float spec(float u){ return texture(uAudio, vec2(clamp(u, 0.01, 0.99), 0.25)).r; }

            vec2 mapSpecies(vec3 p, int sp, float pulse)
            {
              float trailWeight = clamp((-p.y + 0.1) * 0.65, 0.0, 1.5);
              p.x -= uSwayX * trailWeight * trailWeight * 0.45;
              p.z -= uSwayY * trailWeight * trailWeight * 0.45;

              if (sp == 0) // Crown Medusa
              {
                vec3 bp = p - vec3(0.0, 0.28 + 0.10 * pulse, 0.0);
                float rXZ = length(bp.xz);
                float ang = atan(bp.z, bp.x);
                float flare = smoothstep(-0.35, 0.45, bp.y);
                float bellW = mix(0.95 + 0.18 * pulse, 0.62, flare);
                float scallop = 0.045 * cos(ang * 12.0 + sin(uT * 0.8) * 0.6) * (1.0 - flare) * (0.7 + 0.6 * spec(abs(sin(ang * 2.0))));
                vec3 q = vec3(bp.x / bellW, bp.y * 1.25 - 0.12 * cos(rXZ * 2.6 - uT * 2.2 + 2.0 * uBass), bp.z / bellW);
                float outerD = length(q) - 0.72 + scallop;
                float innerD = length(q - vec3(0.0, -0.09, 0.0)) - 0.61;
                float bell = max(outerD, -innerD);
                bell = max(bell, -(bp.y + 0.28 + 0.06 * cos(ang * 12.0)));

                vec3 cp = bp - vec3(0.0, -0.08, 0.0);
                float coreD = length(cp * vec3(1.15, 0.85, 1.15)) - (0.24 + 0.07 * pulse);
                float tentacles = 10.0;
                for (int i = 0; i < 8; i++)
                {
                  float fi = float(i);
                  float a0 = fi * 0.785398 + uT * 0.08 * (mod(fi, 2.0) < 0.5 ? 1.0 : -1.0);
                  float ringR = i < 4 ? 0.18 : 0.60;
                  float len = i < 4 ? 1.55 : 1.75;
                  float yT = clamp((0.18 - p.y) / len, 0.0, 1.0);
                  float band = spec(0.1 + 0.75 * fract(fi * 0.13 + yT * 0.35));
                  float wave = 0.14 * sin(yT * 7.5 - uT * 2.2 + fi * 1.7 + uMid * 2.0) * yT * (1.0 + 0.8 * band);
                  vec2 anchor = vec2(cos(a0), sin(a0)) * (ringR + 0.10 * pulse * (1.0 - yT) + wave);
                  vec2 perp = vec2(-sin(a0), cos(a0)) * (0.08 * cos(yT * 9.0 - uT * 1.8 + fi));
                  vec2 tp = p.xz - (anchor + perp);
                  float rFil = mix(i < 4 ? 0.075 : 0.042, 0.008, yT) * (1.0 + 0.25 * band);
                  float segY = max(max(p.y - 0.15, -len + 0.15 - p.y), 0.0);
                  float td = length(vec3(tp.x, segY, tp.y)) - rFil;
                  tentacles = smin(tentacles, td, 0.09);
                }
                return vec2(smin(smin(bell, tentacles, 0.12), coreD, 0.18), coreD);
              }
              else if (sp == 1) // Ribbon Siphonophore
              {
                float d = 10.0, core = 10.0;
                for (int i = 0; i < 6; i++)
                {
                  float fi = float(i);
                  float s = fi / 5.0;
                  float ph = uT * 0.9 - fi * 0.65;
                  vec3 ctr = vec3(0.42 * sin(ph + uLfo1 * 0.5), 0.85 - fi * 0.36 + 0.08 * pulse * cos(ph), 0.36 * cos(ph * 0.8 + fi * 0.4));
                  float sc = mix(0.38, 0.19, s) * (1.0 + 0.18 * spec(s * 0.8 + 0.1));
                  vec3 lp = (p - ctr);
                  lp.xz = rot(ph * 0.5) * lp.xz;
                  float lobe = length(lp * vec3(1.0, 1.25, 1.0)) - sc;
                  lobe += 0.025 * sin(atan(lp.z, lp.x) * 6.0 + uT * 2.0) * sc;
                  d = smin(d, lobe, 0.22);
                  core = min(core, length(lp) - sc * 0.45);
                }
                vec3 rp = p;
                rp.x += 0.22 * sin(p.y * 3.5 + uT * 1.4 + uMid);
                rp.z += 0.18 * cos(p.y * 2.8 - uT * 1.1);
                float rib = abs(rp.x - 0.12 * sin(rp.z * 5.0 + uT)) - 0.028;
                rib = max(rib, abs(rp.z) - (0.36 + 0.12 * uBass));
                rib = max(rib, max(p.y - 0.6, -1.6 - p.y));
                d = smin(d, rib, 0.16);
                return vec2(d, core);
              }
              else if (sp == 2) // Abyssal Lotus
              {
                vec3 lp = p + vec3(0.0, 0.18, 0.0);
                float ang = atan(lp.z, lp.x);
                float rad = length(lp.xz);
                float d = 10.0;
                float open = 0.55 + 0.45 * clamp(pulse + 0.3 * uBass + 0.2 * uRise, 0.0, 1.2);
                for (int layer = 0; layer < 2; layer++)
                {
                  float fl = float(layer);
                  float count = layer == 0 ? 6.0 : 8.0;
                  float aOff = fl * 0.52 + uT * (layer == 0 ? 0.12 : -0.09);
                  float localA = mod(ang + aOff, 6.2831853 / count) - 3.1415926 / count;
                  float tilt = mix(0.45, 0.92, open) + fl * 0.28;
                  vec3 qp = vec3(cos(localA) * rad, lp.y - fl * 0.06, sin(localA) * rad);
                  qp.xy = rot(-tilt) * qp.xy;
                  float petLen = (0.72 + 0.14 * fl) * (1.0 + 0.2 * spec(abs(localA) * 0.5 + 0.1));
                  vec3 sp3 = vec3((qp.x - petLen * 0.48) / petLen, qp.y / 0.065, qp.z / (0.28 + 0.08 * qp.x));
                  float petal = (length(sp3) - 0.55) * 0.09;
                  d = smin(d, petal, 0.08);
                }
                float coreD = length(lp - vec3(0.0, 0.12, 0.0)) - (0.20 + 0.06 * pulse);
                d = smin(d, coreD, 0.10);
                float stems = length(vec2(p.x + 0.08 * sin(p.y * 4.0 + uT), p.z + 0.08 * cos(p.y * 3.5 + uT))) - mix(0.06, 0.012, clamp(-p.y / 1.4, 0.0, 1.0));
                stems = max(stems, max(p.y + 0.15, -1.55 - p.y));
                d = smin(d, stems, 0.14);
                return vec2(d, coreD);
              }
              else // Comb Ctenophore
              {
                vec3 cp = p;
                cp.y *= 0.85;
                float ang = atan(cp.z, cp.x);
                float ribs = 0.06 * cos(ang * 8.0) * smoothstep(1.0, 0.2, abs(cp.y));
                float band = spec(fract(abs(cp.y) * 0.45 + uT * 0.15));
                float body = length(cp * vec3(1.18, 0.82, 1.18)) - (0.72 + 0.12 * pulse + 0.05 * band) + ribs;
                float inner = length(cp * vec3(1.4, 1.0, 1.4)) - 0.50;
                float shell = max(body, -inner);
                float coreD = length(cp) - 0.28;
                float tent = 10.0;
                for (int s = -1; s <= 1; s += 2)
                {
                  float fs = float(s);
                  float yT = clamp((0.1 - p.y) / 1.7, 0.0, 1.0);
                  vec2 anchor = vec2(fs * (0.45 + 0.25 * sin(yT * 5.0 - uT * 1.8)), 0.18 * cos(yT * 4.5 + uT * 1.3) * fs);
                  float segY = max(max(p.y - 0.1, -1.6 - p.y), 0.0);
                  float td = length(vec3(p.xz - anchor, segY)) - mix(0.038, 0.008, yT);
                  tent = min(tent, td);
                }
                return vec2(smin(smin(shell, tent, 0.08), coreD, 0.2), coreD);
              }
            }

            vec2 mapScene(vec3 p)
            {
              float pulse = sin(uT * 2.1 + uSub * 3.0) * (0.45 + 0.7 * uSub + 0.35 * uBass) + 0.40 * uKick;
              vec2 a = mapSpecies(p, uSpA, pulse);
              if (uMorph >= 0.999) return a;
              vec2 b = mapSpecies(p, uSpB, pulse);
              float m = uMorph * uMorph * (3.0 - 2.0 * uMorph);
              return mix(a, b, m);
            }

            vec3 calcNormal(vec3 p)
            {
              vec2 k = vec2(1.0, -1.0) * 0.004;
              return normalize(k.xyy * mapScene(p + k.xyy).x + k.yyx * mapScene(p + k.yyx).x +
                               k.yxy * mapScene(p + k.yxy).x + k.xxx * mapScene(p + k.xxx).x);
            }

            void main()
            {
              float asp = uResRender.x / max(1.0, uResRender.y);
              vec2 p = (vUv - 0.5) * vec2(asp, 1.0);

              vec3 bg = mix(vec3(0.006, 0.010, 0.024), vec3(0.016, 0.028, 0.055) + uP1 * 0.05, smoothstep(0.0, 1.0, vUv.y));
              float sunAng = atan(p.x, 1.4 - p.y);
              float shaft = pow(0.5 + 0.5 * sin(sunAng * 9.0 + uT * 0.25), 3.0) * smoothstep(-0.3, 1.0, vUv.y);
              bg += mix(uP1, uP0, 0.4) * shaft * (0.045 + 0.09 * uRise + 0.06 * uKick);

              for (int layer = 0; layer < 3; layer++)
              {
                float fl = float(layer);
                float sc = mix(9.0, 24.0, fl / 2.0);
                vec2 mp = p * sc + vec2(uT * (0.03 + 0.02 * fl), -uT * (0.06 + 0.04 * fl)) + vec2(uLfo1 * 0.15, 0.0);
                vec2 gi = floor(mp), gf = fract(mp) - 0.5;
                float r = hash(gi + fl * 37.0);
                if (r > 0.87)
                {
                  vec2 off = vec2(hash(gi + 11.3), hash(gi + 29.7)) - 0.5;
                  float rad = mix(0.14, 0.06, fl / 2.0);
                  float d = length(gf - off * 0.55);
                  float mote = smoothstep(rad, rad * 0.15, d);
                  vec3 mc = mix(uP0, uP1, fract(r * 13.7));
                  bg += mc * mote * (0.12 + 0.85 * uHigh + 0.65 * uSnare) * (0.4 + 0.6 * sin(uT * 1.4 + r * 50.0));
                }
              }

              vec3 ro = vec3(0.0, -0.15, -uDist);
              vec3 rd = normalize(vec3(p, 1.45));
              ro.yz = rot(uPitch) * ro.yz; rd.yz = rot(uPitch) * rd.yz;
              ro.xz = rot(uYaw) * ro.xz;   rd.xz = rot(uYaw) * rd.xz;

              vec3 accum = vec3(0.0);
              float transmittance = 1.0;
              float b = dot(ro, rd);
              float disc = b * b - (dot(ro, ro) - 2.6 * 2.6);
              if (disc > 0.0)
              {
                float sq = sqrt(disc);
                float tt = max(-b - sq, 0.0);
                float tEnd = -b + sq;
                vec3 L1 = normalize(vec3(-0.35, 0.85, -0.45));
                for (int i = 0; i < 64; i++)
                {
                  if (tt > tEnd || transmittance < 0.02) break;
                  vec3 pos = ro + rd * tt;
                  vec2 res = mapScene(pos);
                  float d = res.x, coreD = res.y;
                  float sss = exp(-max(coreD, 0.0) * 3.4);
                  float spBand = spec(fract(0.5 + atan(pos.z, pos.x) * 0.15915 + pos.y * 0.25 - uT * 0.08));
                  vec3 bioCol = mix(uP0, uP1, clamp(0.5 + 0.5 * pos.y, 0.0, 1.0));
                  bioCol = mix(bioCol, uP2, smoothstep(0.1, 0.8, spBand));

                  float fogShell = exp(-max(d, 0.0) * 18.0) * (0.045 + 0.055 * uLev + 0.05 * uKick + 0.04 * uRise);
                  accum += transmittance * bioCol * (fogShell + sss * 0.028 * (0.45 + 0.8 * uBass + 0.5 * uRise));

                  if (d < 0.004)
                  {
                    vec3 n = calcNormal(pos);
                    float nv = clamp(dot(n, -rd), 0.0, 1.0);
                    float fres = pow(1.0 - nv, 2.8);
                    float dif = max(dot(n, L1), 0.0);
                    vec3 H1 = normalize(L1 - rd);
                    float glint = pow(max(dot(n, H1), 0.0), 96.0);
                    vec3 irid = 0.5 + 0.5 * cos(6.28318 * (vec3(0.0, 0.33, 0.67) + fres * 1.4 + spBand * 0.45 + pos.y * 0.25 + uT * 0.05));
                    vec3 shellCol = bioCol * (0.28 + 0.55 * dif + sss * 0.85) + mix(bioCol, irid, 0.55) * fres * (1.25 + 0.6 * uHigh + 0.5 * uSnare);
                    shellCol += vec3(1.0, 0.98, 0.96) * glint * 0.95;
                    float alpha = clamp(0.16 + 0.68 * fres + 0.22 * sss, 0.0, 0.88);
                    accum += transmittance * shellCol * alpha;
                    transmittance *= (1.0 - alpha * 0.72);
                    tt += max(0.045, abs(d) + 0.035);
                  }
                  else
                  {
                    tt += max(d * 0.68, 0.022);
                  }
                }
              }

              float ring = exp(-pow(length(p) - (0.35 + 0.55 * (1.0 - uKick)), 2.0) * 110.0) * uKick;
              accum += mix(uP2, uP1, 0.5) * ring * 0.38;

              vec3 col = bg * transmittance + accum;
              o = vec4(clamp(col, 0.0, 6.0), 1.0);
            })");

        pBloom = gl.compile (H + R"(uniform sampler2D uS; uniform vec2 uTx;
            void main(){
              vec3 c = 0.25 * (
                texture(uS, vUv + vec2(-uTx.x, -uTx.y)).rgb +
                texture(uS, vUv + vec2( uTx.x, -uTx.y)).rgb +
                texture(uS, vUv + vec2(-uTx.x,  uTx.y)).rgb +
                texture(uS, vUv + vec2( uTx.x,  uTx.y)).rgb);
              float l = dot(max(c, vec3(0.0)), vec3(0.2126, 0.7152, 0.0722));
              vec3 g = max(c, vec3(0.0)) * smoothstep(0.18, 0.95, l);
              o = vec4(clamp(g, 0.0, 4.0), 1.0);
            })");

        pComp = gl.compile (H + R"(uniform sampler2D uScene, uBloom; uniform float uLev, uHit, uRise, uAsp;
            void main(){
              vec2 q = vUv - 0.5;
              vec2 disp = q * (0.0035 * uHit);
              vec3 sc = vec3(texture(uScene, vUv + disp).r, texture(uScene, vUv).g, texture(uScene, vUv - disp).b);
              vec3 bl = texture(uBloom, vUv).rgb;
              vec3 col = sc + bl * (0.48 + 0.25 * uLev + 0.25 * uHit + 0.18 * uRise);
              vec2 vq = q; vq.x *= uAsp * 0.75;
              col *= 1.0 - dot(vq, vq) * 0.24;
              float l = dot(col, vec3(0.2126, 0.7152, 0.0722));
              float ml = 1.0 - exp(-l * 1.45);
              vec3 hueCol = (col / (l + 1e-4)) * ml;
              col = mix(hueCol, 1.0 - exp(-col * 1.45), smoothstep(0.8, 2.5, l) * 0.45);
              o = vec4(frameMask(clamp(col, 0.0, 1.0), vUv), 1.0);
            })");

        return pRay && pBloom && pComp;
    }

    void release (VizGL& gl) override
    {
        pRay.reset(); pBloom.reset(); pComp.reset();
        gl.freeTarget (sceneFbo); gl.freeTarget (bloomA); gl.freeTarget (bloomB);
        sceneW = sceneH = bloomW = bloomH = 0;
    }

    void setSubMode (int idx, bool immediate) override
    {
        const int next = juce::jlimit (0, 3, idx);
        if (immediate) { species = targetSpecies = next; speciesMorph = 1.0f; return; }
        if (next == targetSpecies) return;
        species = targetSpecies;
        targetSpecies = next;
        speciesMorph = 0.0f;
    }
    int getSubMode() const override { return targetSpecies; }
    int numSubModes() const override { return 4; }
    void onWheel (float delta) override { camDist = juce::jlimit (2.4f, 5.2f, camDist - delta * 0.22f); }

    void step (VizGL&, float dt, const std::vector<VizDrag>& drags) override
    {
        t += dt;
        for (const auto& d : drags)
        {
            velYaw   += d.dx * 12.0f;
            velPitch -= d.dy * 9.0f;
            swayX = juce::jlimit (-1.2f, 1.2f, swayX + d.dx * 5.0f);
            swayY = juce::jlimit (-1.2f, 1.2f, swayY + d.dy * 5.0f);
        }
        camYaw   += velYaw * dt;
        camPitch = juce::jlimit (-0.9f, 0.9f, camPitch + velPitch * dt);
        velYaw   *= std::exp (-dt * 4.5f);
        velPitch *= std::exp (-dt * 4.5f);
        swayX    *= std::exp (-dt * 2.2f);
        swayY    *= std::exp (-dt * 2.2f);

        if (speciesMorph < 1.0f)
        {
            speciesMorph = juce::jmin (1.0f, speciesMorph + dt * 0.72f);
            if (speciesMorph >= 1.0f) species = targetSpecies;
        }
    }

    void draw (VizGL& gl, int w, int h) override
    {
        using namespace juce::gl;
        GLint maxTex = 4096;
        glGetIntegerv (GL_MAX_TEXTURE_SIZE, &maxTex);
        const int rw = juce::jlimit (256, (int) maxTex, (int) std::round ((float) w * gl.renderScale));
        const int rh = juce::jlimit (144, (int) maxTex, (int) std::round ((float) h * gl.renderScale));
        if (rw != sceneW || rh != sceneH || sceneFbo.fbo == 0)
        {
            gl.freeTarget (sceneFbo); gl.freeTarget (bloomA); gl.freeTarget (bloomB);
            sceneW = rw; sceneH = rh;
            bloomW = juce::jmax (128, rw / 4);
            bloomH = juce::jmax (72, rh / 4);
            sceneFbo = gl.makeTarget (sceneW, sceneH, GL_RGBA16F, GL_HALF_FLOAT, GL_LINEAR, GL_CLAMP_TO_EDGE);
            bloomA   = gl.makeTarget (bloomW, bloomH, GL_RGBA16F, GL_HALF_FLOAT, GL_LINEAR, GL_CLAMP_TO_EDGE);
            bloomB   = gl.makeTarget (bloomW, bloomH, GL_RGBA16F, GL_HALF_FLOAT, GL_LINEAR, GL_CLAMP_TO_EDGE);
        }

        const auto& a = gl.audio;
        pRay->use();
        gl.bindTex (*pRay, "uAudio", 0, gl.audioTex);
        pRay->setUniform ("uResRender", (GLfloat) sceneW, (GLfloat) sceneH);
        pRay->setUniform ("uT", t);
        pRay->setUniform ("uSub", a.sub);
        pRay->setUniform ("uBass", a.bass);
        pRay->setUniform ("uMid", a.mid);
        pRay->setUniform ("uHigh", a.high);
        pRay->setUniform ("uLev", a.level);
        pRay->setUniform ("uKick", a.kickEnv);
        pRay->setUniform ("uSnare", a.snareEnv);
        pRay->setUniform ("uRise", a.rise);
        pRay->setUniform ("uLfo1", a.lfo1);
        pRay->setUniform ("uLfo2", a.lfo2);
        pRay->setUniform ("uYaw", camYaw + t * 0.14f + a.lfo1 * 0.35f);
        pRay->setUniform ("uPitch", camPitch + 0.08f * std::sin (t * 0.19f) + a.lfo2 * 0.20f);
        pRay->setUniform ("uDist", camDist);
        pRay->setUniform ("uSwayX", swayX + 0.25f * std::sin (t * 0.6f));
        pRay->setUniform ("uSwayY", swayY + 0.20f * std::cos (t * 0.5f));
        pRay->setUniform ("uMorph", speciesMorph);
        pRay->setUniform ("uSpA", (GLint) species);
        pRay->setUniform ("uSpB", (GLint) targetSpecies);
        gl.setFrameUniforms (*pRay, sceneW, sceneH);
        gl.bindTarget (sceneFbo); gl.drawQuad();

        pBloom->use();
        gl.bindTex (*pBloom, "uS", 0, sceneFbo.tex);
        pBloom->setUniform ("uTx", 1.0f / (float) sceneW, 1.0f / (float) sceneH);
        gl.setFrameUniforms (*pBloom, bloomW, bloomH);
        gl.bindTarget (bloomA); gl.drawQuad();

        gl.blurBloom (bloomA, bloomB, 1.65f);

        gl.bindScreen (w, h);
        pComp->use();
        gl.bindTex (*pComp, "uScene", 0, sceneFbo.tex);
        gl.bindTex (*pComp, "uBloom", 1, bloomA.tex);
        pComp->setUniform ("uLev", a.level);
        pComp->setUniform ("uHit", a.hitEnv);
        pComp->setUniform ("uRise", a.rise);
        pComp->setUniform ("uAsp", gl.aspect);
        gl.setFrameUniforms (*pComp, w, h);
        gl.drawQuad();
    }

private:
    int species = 0, targetSpecies = 0, sceneW = 0, sceneH = 0, bloomW = 0, bloomH = 0;
    float t = 0.0f, speciesMorph = 1.0f, camYaw = 0.0f, camPitch = 0.10f, velYaw = 0.0f, velPitch = 0.0f, swayX = 0.0f, swayY = 0.0f, camDist = 3.55f;
    VizTarget sceneFbo, bloomA, bloomB;
    std::unique_ptr<juce::OpenGLShaderProgram> pRay, pBloom, pComp;
};

//==============================================================================
// World 5: Aetherium (Wave-Membrane PDE + 4K Chromatic Caustics & Silk Aurora)
//==============================================================================
class AetherWorld : public VizWorld
{
public:
    bool create (VizGL& gl) override
    {
        using namespace juce::gl;
        GLint maxTex = 4096;
        glGetIntegerv (GL_MAX_TEXTURE_SIZE, &maxTex);
        const int targetMW = gl.quality == VizQuality::Standalone4K ? 1024 : 768;
        MW = juce::jlimit (384, juce::jmin (1024, (int) maxTex), targetMW);
        MH = juce::jmax (216, (int) std::round ((float) MW / gl.aspect));
        BW = juce::jmax (192, MW / 2);
        BH = juce::jmax (108, MH / 2);

        wave   = { gl.makeTarget (MW, MH, GL_RGBA16F, GL_HALF_FLOAT, GL_LINEAR, GL_CLAMP_TO_EDGE),
                   gl.makeTarget (MW, MH, GL_RGBA16F, GL_HALF_FLOAT, GL_LINEAR, GL_CLAMP_TO_EDGE) };
        bloomA = gl.makeTarget (BW, BH, GL_RGBA16F, GL_HALF_FLOAT, GL_LINEAR, GL_CLAMP_TO_EDGE);
        bloomB = gl.makeTarget (BW, BH, GL_RGBA16F, GL_HALF_FLOAT, GL_LINEAR, GL_CLAMP_TO_EDGE);

        const auto H = gl.head();
        pImpulse = gl.compile (H + R"(uniform sampler2D uW; uniform vec2 uPt; uniform float uR, uAmp, uAsp;
            void main(){
              vec2 p = vUv - uPt; p.x *= uAsp;
              float g = exp(-dot(p, p) / max(uR, 1e-6));
              vec4 st = texture(uW, vUv);
              st.r = clamp(st.r + g * uAmp, -2.5, 2.5);
              st.g = clamp(st.g + g * uAmp * 0.5, -2.5, 2.5);
              o = st;
            })");

        pWave = gl.compile (H + R"(uniform sampler2D uW, uAudio; uniform vec2 uTx;
            uniform float uT, uSub, uBass, uMid, uRise, uLfo1, uLfo2, uC2, uDamp;
            void main(){
              vec4 c  = texture(uW, vUv);
              float L = texture(uW, vUv - vec2(uTx.x, 0.0)).r;
              float R = texture(uW, vUv + vec2(uTx.x, 0.0)).r;
              float B = texture(uW, vUv - vec2(0.0, uTx.y)).r;
              float T = texture(uW, vUv + vec2(0.0, uTx.y)).r;
              float lap = (L + R + B + T - 4.0 * c.r);

              vec2 p = (vUv - 0.5) * 6.2831853;
              float m1 = 2.0 + floor(1.5 + 2.5 * max(uSub, uBass));
              float n1 = 3.0 + floor(1.5 + 2.5 * uMid);
              float chladni = cos(m1 * p.x + uT * 0.25 + uLfo1) * cos(n1 * p.y - uT * 0.20)
                            - cos(n1 * p.x - uT * 0.18) * cos(m1 * p.y + uT * 0.22 + uLfo2);
              float wv = texture(uAudio, vec2(vUv.x, 0.75)).r;
              float sp = texture(uAudio, vec2(abs(vUv.x - 0.5) * 2.0, 0.25)).r;
              float edgeEnv = smoothstep(0.0, 0.14, vUv.x) * smoothstep(1.0, 0.86, vUv.x)
                            * smoothstep(0.0, 0.14, vUv.y) * smoothstep(1.0, 0.86, vUv.y);
              float force = (chladni * (0.0028 + 0.007 * uBass + 0.005 * uRise) + wv * sp * 0.012 * exp(-pow((vUv.y - 0.5) * 3.5, 2.0))) * edgeEnv;

              float vel = (c.g + uC2 * lap + force) * mix(0.92, uDamp, edgeEnv);
              float h = clamp((c.r + vel) * mix(0.95, 0.996, edgeEnv), -2.5, 2.5);
              if (isnan(h) || isinf(h) || isnan(vel) || isinf(vel)) { h = 0.0; vel = 0.0; }
              float en = mix(c.b, clamp(abs(h) + abs(vel) * 2.0, 0.0, 2.0), 0.15);
              o = vec4(h, clamp(vel, -2.5, 2.5), en, 1.0);
            })");

        pCausticBloom = gl.compile (H + R"(uniform sampler2D uW; uniform vec2 uTx; uniform float uT, uHigh, uHit, uRise;
            void main(){
              float hL = texture(uW, vUv - vec2(uTx.x, 0.0)).r, hR = texture(uW, vUv + vec2(uTx.x, 0.0)).r;
              float hB = texture(uW, vUv - vec2(0.0, uTx.y)).r, hT = texture(uW, vUv + vec2(0.0, uTx.y)).r;
              float hC = texture(uW, vUv).r;
              float lap = hL + hR + hB + hT - 4.0 * hC;
              float caus = pow(clamp(1.0 / max(0.22, 1.0 + lap * (9.0 + 6.0 * uRise)), 0.0, 4.0), 2.4) * 0.25;
              vec2 g = vec2(hR - hL, hT - hB);
              vec3 c = mix(uP0, uP1, 0.5 + 0.5 * sin(g.x * 8.0 + uT * 0.2)) * caus * smoothstep(0.08, 0.8, caus);
              c += uP2 * pow(clamp(length(g) * 6.0, 0.0, 1.5), 2.0) * (0.15 + 0.4 * uHit + 0.25 * uHigh);
              o = vec4(clamp(c, 0.0, 4.0), 1.0);
            })");

        pShow = gl.compile (H + R"(uniform sampler2D uW, uB, uAudio; uniform vec2 uTx;
            uniform float uT, uBass, uMid, uHigh, uLev, uHit, uSnare, uRise, uLfo1, uLfo2, uAsp, uMorph;
            uniform int uModeA, uModeB;

            vec2 silkCurl(vec2 p, float t){
              float n1 = n2(p + vec2(t * 0.14, -t * 0.09));
              float n2b = n2(p * 1.9 - vec2(t * 0.11, t * 0.16));
              return vec2(cos(n1 * 6.28318), sin(n2b * 6.28318));
            }
            float causAt(vec2 uv, vec2 gOff, float focal){
              vec2 p = uv + gOff;
              float hL = texture(uW, p - vec2(uTx.x * 1.5, 0.0)).r;
              float hR = texture(uW, p + vec2(uTx.x * 1.5, 0.0)).r;
              float hB = texture(uW, p - vec2(0.0, uTx.y * 1.5)).r;
              float hT = texture(uW, p + vec2(0.0, uTx.y * 1.5)).r;
              float hC = texture(uW, p).r;
              float lap = (hL + hR + hB + hT - 4.0 * hC);
              vec2 ap = (p - 0.5) * vec2(uAsp, 1.0) * 18.0;
              float micro = 0.08 * cos(ap.x + uT * 0.4) * cos(ap.y - uT * 0.35);
              float denom = max(0.16, 1.0 + (lap * 11.0 + micro) * focal);
              return pow(clamp(0.95 / denom, 0.0, 3.8), 2.5);
            }

            vec3 renderMode(int mode, vec2 uv, vec2 grad, float curSp)
            {
              float focal = 1.15 + 0.85 * uRise + 0.55 * uLev;
              float dispAmt = (0.008 + 0.022 * uHigh + 0.022 * uSnare + 0.016 * uHit) * (mode == 3 ? 1.55 : 1.0);
              float cR = causAt(uv, grad * (0.045 - dispAmt), focal);
              float cG = causAt(uv, grad * 0.045, focal);
              float cB = causAt(uv, grad * (0.045 + dispAmt), focal);
              vec3 prism = vec3(cR, cG, cB);

              vec2 p = (uv - 0.5) * vec2(uAsp, 1.0);
              vec2 sw = silkCurl(p * (mode == 1 ? 2.4 : 3.2) + grad * 0.8, uT * (0.8 + 0.6 * uMid));
              float ribbon = 0.0;
              for (int k = 0; k < 3; k++)
              {
                float fk = float(k);
                vec2 qp = p * (1.8 + 0.9 * fk) + sw * (0.35 + 0.35 * uMid + 0.2 * uLfo1) + grad * (0.25 + 0.1 * fk);
                float f = abs(sin(qp.y * 3.1 + sin(qp.x * 2.2 + uT * (0.3 + 0.08 * fk)) + curSp * 1.4));
                ribbon += exp(-f * (7.5 + 3.0 * fk + 4.0 * uRise)) * (0.65 - 0.15 * fk);
              }

              vec3 aCol = mix(uP0, uP1, 0.5 + 0.5 * sin(sw.x * 3.0 + p.x * 1.6 + uT * 0.12));
              aCol = mix(aCol, uP2, clamp(curSp * 0.9, 0.0, 1.0));
              vec3 cTint = mix(mix(uP1, uP2, 0.5), uP3, clamp(cG * 0.35, 0.0, 1.0));

              if (mode == 0)      return aCol * ribbon * 0.65 + prism * mix(vec3(1.0), cTint, 0.65) * 0.55;
              else if (mode == 1) return aCol * ribbon * 1.15 + prism * cTint * 0.30;
              else if (mode == 2) return mix(uP0, uP2, 0.5 + 0.5 * cos(length(p) * 6.0 - uT)) * ribbon * 0.55 + prism * mix(cTint, aCol, 0.5) * 0.72;
              else                return aCol * ribbon * 0.50 + prism * mix(vec3(1.0), cTint, 0.45) * 0.82;
            }

            void main(){
              vec2 s1 = uTx * 1.5;
              float hL = texture(uW, vUv - vec2(s1.x, 0.0)).r, hR = texture(uW, vUv + vec2(s1.x, 0.0)).r;
              float hB = texture(uW, vUv - vec2(0.0, s1.y)).r, hT = texture(uW, vUv + vec2(0.0, s1.y)).r;
              vec2 grad = vec2(hR - hL, hT - hB);
              float curSp = texture(uAudio, vec2(clamp(abs(vUv.x - 0.5) * 2.0, 0.02, 0.98), 0.25)).r;

              vec3 a = renderMode(uModeA, vUv, grad, curSp);
              vec3 light = a;
              if (uMorph < 0.999)
              {
                vec3 b = renderMode(uModeB, vUv, grad, curSp);
                float m = uMorph * uMorph * (3.0 - 2.0 * uMorph);
                light = mix(a, b, m);
              }

              vec2 q = vUv - 0.5; q.x *= uAsp * 0.82;
              vec3 bg = vec3(0.008, 0.010, 0.022) + mix(uP3, uP0, 0.35) * 0.09 * exp(-dot(q, q) * 2.4) * (0.4 + 0.8 * uLev + 0.5 * uRise);
              vec3 col = bg + light + texture(uB, vUv).rgb * (0.55 + 0.35 * uLev + 0.45 * uHit + 0.3 * uRise);
              col *= 1.0 - dot(q, q) * 0.24;

              float l = dot(col, vec3(0.2126, 0.7152, 0.0722));
              float ml = 1.0 - exp(-l * 1.35);
              vec3 hueCol = (col / (l + 1e-4)) * ml;
              col = mix(hueCol, 1.0 - exp(-col * 1.35), smoothstep(0.75, 2.4, l) * 0.42);
              o = vec4(frameMask(clamp(col, 0.0, 1.0), vUv), 1.0);
            })");

        return pImpulse && pWave && pCausticBloom && pShow;
    }

    void release (VizGL& gl) override
    {
        pImpulse.reset(); pWave.reset(); pCausticBloom.reset(); pShow.reset();
        gl.freePair (wave);
        gl.freeTarget (bloomA); gl.freeTarget (bloomB);
    }

    void setSubMode (int idx, bool immediate) override
    {
        const int next = juce::jlimit (0, 3, idx);
        if (immediate) { crystalMode = targetMode = next; modeMorph = 1.0f; return; }
        if (next != targetMode)
        {
            crystalMode = targetMode;
            targetMode = next;
            modeMorph = 0.0f;
        }
        needBurst = true;
    }
    int getSubMode() const override { return targetMode; }
    int numSubModes() const override { return 4; }

    void step (VizGL& gl, float dt, const std::vector<VizDrag>& drags) override
    {
        t += dt;
        if (modeMorph < 1.0f)
        {
            modeMorph = juce::jmin (1.0f, modeMorph + dt * 0.72f);
            if (modeMorph >= 1.0f) crystalMode = targetMode;
        }

        if (needBurst)
        {
            needBurst = false;
            for (int i = 0; i < 4; ++i)
            {
                pImpulse->use();
                gl.bindTex (*pImpulse, "uW", 0, wave.r().tex);
                pImpulse->setUniform ("uPt", 0.20f + 0.60f * gl.rng.nextFloat(), 0.20f + 0.60f * gl.rng.nextFloat());
                pImpulse->setUniform ("uR", 0.0022f);
                pImpulse->setUniform ("uAmp", 0.85f);
                pImpulse->setUniform ("uAsp", gl.aspect);
                gl.bindTarget (wave.w()); gl.drawQuad(); wave.swap();
            }
        }

        for (const auto& d : drags)
        {
            pImpulse->use();
            gl.bindTex (*pImpulse, "uW", 0, wave.r().tex);
            pImpulse->setUniform ("uPt", d.x, d.y);
            pImpulse->setUniform ("uR", 0.0014f);
            pImpulse->setUniform ("uAmp", 0.75f);
            pImpulse->setUniform ("uAsp", gl.aspect);
            gl.bindTarget (wave.w()); gl.drawQuad(); wave.swap();
        }

        const auto& a = gl.audio;
        if (a.kickHit > 0.05f)
        {
            pImpulse->use();
            gl.bindTex (*pImpulse, "uW", 0, wave.r().tex);
            pImpulse->setUniform ("uPt", 0.5f + 0.12f * a.lfo1, 0.5f + 0.12f * a.lfo2);
            pImpulse->setUniform ("uR", 0.0018f);
            pImpulse->setUniform ("uAmp", 1.15f * a.kickHit);
            pImpulse->setUniform ("uAsp", gl.aspect);
            gl.bindTarget (wave.w()); gl.drawQuad(); wave.swap();
        }

        const float tx[2] { 1.0f / (float) MW, 1.0f / (float) MH };
        for (int s = 0; s < 2; ++s)
        {
            pWave->use();
            gl.bindTex (*pWave, "uW", 0, wave.r().tex);
            gl.bindTex (*pWave, "uAudio", 1, gl.audioTex);
            pWave->setUniform ("uTx", tx[0], tx[1]);
            pWave->setUniform ("uT", t + (float) s * 0.008f);
            pWave->setUniform ("uSub", a.sub);
            pWave->setUniform ("uBass", a.bass);
            pWave->setUniform ("uMid", a.mid);
            pWave->setUniform ("uRise", a.rise);
            pWave->setUniform ("uLfo1", a.lfo1);
            pWave->setUniform ("uLfo2", a.lfo2);
            pWave->setUniform ("uC2", 0.19f + 0.045f * a.rise);
            pWave->setUniform ("uDamp", 0.992f - 0.004f * a.high);
            gl.bindTarget (wave.w()); gl.drawQuad(); wave.swap();
        }
    }

    void draw (VizGL& gl, int w, int h) override
    {
        pCausticBloom->use();
        gl.bindTex (*pCausticBloom, "uW", 0, wave.r().tex);
        pCausticBloom->setUniform ("uTx", 1.5f / (float) MW, 1.5f / (float) MH);
        pCausticBloom->setUniform ("uT", t);
        pCausticBloom->setUniform ("uHigh", gl.audio.high);
        pCausticBloom->setUniform ("uHit", gl.audio.hitEnv);
        pCausticBloom->setUniform ("uRise", gl.audio.rise);
        gl.setFrameUniforms (*pCausticBloom, BW, BH);
        gl.bindTarget (bloomA); gl.drawQuad();

        gl.blurBloom (bloomA, bloomB, 1.65f);

        gl.bindScreen (w, h);
        const auto& a = gl.audio;
        pShow->use();
        gl.bindTex (*pShow, "uW", 0, wave.r().tex);
        gl.bindTex (*pShow, "uB", 1, bloomA.tex);
        gl.bindTex (*pShow, "uAudio", 2, gl.audioTex);
        pShow->setUniform ("uTx", 1.0f / (float) MW, 1.0f / (float) MH);
        pShow->setUniform ("uT", t);
        pShow->setUniform ("uBass", a.bass);
        pShow->setUniform ("uMid", a.mid);
        pShow->setUniform ("uHigh", a.high);
        pShow->setUniform ("uLev", a.level);
        pShow->setUniform ("uHit", a.hitEnv);
        pShow->setUniform ("uSnare", a.snareEnv);
        pShow->setUniform ("uRise", a.rise);
        pShow->setUniform ("uLfo1", a.lfo1);
        pShow->setUniform ("uLfo2", a.lfo2);
        pShow->setUniform ("uAsp", gl.aspect);
        pShow->setUniform ("uMorph", modeMorph);
        pShow->setUniform ("uModeA", (GLint) crystalMode);
        pShow->setUniform ("uModeB", (GLint) targetMode);
        gl.setFrameUniforms (*pShow, w, h);
        gl.drawQuad();
    }

private:
    int MW = 768, MH = 432, BW = 384, BH = 216, crystalMode = 0, targetMode = 0;
    float t = 0.0f, modeMorph = 1.0f;
    bool needBurst = false;
    VizPair wave;
    VizTarget bloomA, bloomB;
    std::unique_ptr<juce::OpenGLShaderProgram> pImpulse, pWave, pCausticBloom, pShow;
};
