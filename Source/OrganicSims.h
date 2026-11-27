#pragma once
#include "FlowSims.h"

//==============================================================================
// Abyssal Biolume: Native 4K Volumetric 3D Glass Medusae, Siphonophore & Sea Lotus
//==============================================================================
class BiolumeGL : public GpuSim
{
public:
    explicit BiolumeGL (VizFeed& f) : GpuSim (f) { start(); }
    ~BiolumeGL() override { stop(); }

private:
    bool createSim() override
    {
        const auto H = head();
        pRay = compile (H + R"(uniform sampler2D uAudio; uniform vec2 uResRender;
            uniform float uT, uBass, uMid, uHigh, uLev, uHit, uRise, uLfo1, uLfo2, uYaw, uPitch, uSwayX, uSwayY, uMorph;
            uniform int uSpA, uSpB;

            float hash3(vec3 p){ p = fract(p * 0.3183099 + 0.1); p *= 17.0; return fract(p.x * p.y * p.z * (p.x + p.y + p.z)); }
            float n3(vec3 x){
              vec3 i = floor(x), f = fract(x); f = f * f * (3.0 - 2.0 * f);
              return mix(mix(mix(hash3(i), hash3(i + vec3(1,0,0)), f.x),
                             mix(hash3(i + vec3(0,1,0)), hash3(i + vec3(1,1,0)), f.x), f.y),
                         mix(mix(hash3(i + vec3(0,0,1)), hash3(i + vec3(1,0,1)), f.x),
                             mix(hash3(i + vec3(0,1,1)), hash3(i + vec3(1,1,1)), f.x), f.y), f.z);
            }
            mat2 rot(float a){ float c = cos(a), s = sin(a); return mat2(c, -s, s, c); }
            float smin(float a, float b, float k){ float h = clamp(0.5 + 0.5 * (b - a) / k, 0.0, 1.0); return mix(b, a, h) - k * h * (1.0 - h); }
            float spec(float u){ return texture(uAudio, vec2(clamp(u, 0.01, 0.99), 0.25)).r; }

            // returns vec2(sdf, coreGlowDist)
            vec2 mapSpecies(vec3 p, int sp, float pulse)
            {
              // apply fluid water current bend to trailing structures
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

                // core lantern + 4 spiral oral arms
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
                // flowing bioluminescent ribbon curtain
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
                // trailing anchor roots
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
                // two sweeping feathered tentacles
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
              float pulse = sin(uT * 2.1 + uBass * 3.0) * (0.5 + 0.7 * uBass) + 0.35 * uHit;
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

              // abyssal ocean depth gradient + volumetric surface light rays
              vec3 bg = mix(vec3(0.006, 0.010, 0.024), vec3(0.016, 0.028, 0.055) + uP1 * 0.05, smoothstep(0.0, 1.0, vUv.y));
              float sunAng = atan(p.x, 1.4 - p.y);
              float shaft = pow(0.5 + 0.5 * sin(sunAng * 9.0 + uT * 0.25), 3.0) * smoothstep(-0.3, 1.0, vUv.y);
              bg += mix(uP1, uP0, 0.4) * shaft * (0.045 + 0.09 * uRise + 0.06 * uHit);

              // depth bokeh marine snow reacting to highs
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
                  bg += mc * mote * (0.12 + 0.85 * uHigh) * (0.4 + 0.6 * sin(uT * 1.4 + r * 50.0));
                }
              }

              // camera setup
              vec3 ro = vec3(0.0, -0.15, -3.55);
              vec3 rd = normalize(vec3(p, 1.45));
              ro.yz = rot(uPitch) * ro.yz; rd.yz = rot(uPitch) * rd.yz;
              ro.xz = rot(uYaw) * ro.xz;   rd.xz = rot(uYaw) * rd.xz;

              // bounding sphere volumetric translucent raymarch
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
                  float d = res.x;
                  float coreD = res.y;

                  // subsurface inner bioluminescence glow
                  float sss = exp(-max(coreD, 0.0) * 3.4);
                  float spBand = spec(fract(0.5 + atan(pos.z, pos.x) * 0.15915 + pos.y * 0.25 - uT * 0.08));
                  vec3 bioCol = mix(uP0, uP1, clamp(0.5 + 0.5 * pos.y, 0.0, 1.0));
                  bioCol = mix(bioCol, uP2, smoothstep(0.1, 0.8, spBand));

                  // soft volume glow around translucent membranes
                  float fogShell = exp(-max(d, 0.0) * 18.0) * (0.045 + 0.055 * uLev + 0.04 * uHit + 0.04 * uRise);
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
                    vec3 shellCol = bioCol * (0.28 + 0.55 * dif + sss * 0.85) + mix(bioCol, irid, 0.55) * fres * (1.25 + 0.6 * uHigh);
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

              // subtle radial bioluminescent shockwave on hits
              float shockR = fract(uT * 0.7) * 1.2;
              float ring = exp(-pow(length(p) - (0.35 + 0.55 * (1.0 - uHit)), 2.0) * 110.0) * uHit;
              accum += mix(uP2, uP1, 0.5) * ring * 0.35;

              vec3 col = bg * transmittance + accum;
              o = vec4(clamp(col, 0.0, 6.0), 1.0);
            })");

        pBloom = compile (H + R"(uniform sampler2D uS; uniform vec2 uTx;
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

        pBlur = compile (H + R"(uniform sampler2D uT; uniform vec2 uDir;
            void main(){
              vec3 s = texture(uT, vUv).rgb * 0.227027;
              s += (texture(uT, vUv + uDir * 1.0).rgb + texture(uT, vUv - uDir * 1.0).rgb) * 0.1945946;
              s += (texture(uT, vUv + uDir * 2.0).rgb + texture(uT, vUv - uDir * 2.0).rgb) * 0.1216216;
              s += (texture(uT, vUv + uDir * 3.0).rgb + texture(uT, vUv - uDir * 3.0).rgb) * 0.054054;
              s += (texture(uT, vUv + uDir * 4.0).rgb + texture(uT, vUv - uDir * 4.0).rgb) * 0.016216;
              o = vec4(clamp(s, 0.0, 4.0), 1.0);
            })");

        pComp = compile (H + R"(uniform sampler2D uScene, uBloom; uniform float uLev, uHit, uRise, uAsp;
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

        return pRay && pBloom && pBlur && pComp;
    }

    void releaseSim() override
    {
        for (auto* p : { &pRay, &pBloom, &pBlur, &pComp }) p->reset();
        freeTarget (sceneFbo); freeTarget (bloomA); freeTarget (bloomB);
        sceneW = sceneH = bloomW = bloomH = 0;
    }

    void onReshuffle() override
    {
        species = targetSpecies;
        targetSpecies = (targetSpecies + 1) % 4;
        speciesMorph = 0.0f;
    }

    void stepSim (float dt) override
    {
        t += dt;
        frameAvg = frameAvg * 0.92 + (double) dt * 0.08;
        if ((scaleTimer += dt) > 1.0)
        {
            scaleTimer = 0.0;
            if (frameAvg > 0.022 && renderScale > 0.65f) renderScale = juce::jmax (0.65f, renderScale * 0.90f);
            else if (frameAvg < 0.017 && renderScale < 1.0f) renderScale = juce::jmin (1.0f, renderScale * 1.08f);
        }

        for (const auto& d : consumeDrags())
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

    void ensureTargets (int w, int h)
    {
        using namespace juce::gl;
        GLint maxTex = 4096;
        glGetIntegerv (GL_MAX_TEXTURE_SIZE, &maxTex);
        const int rw = juce::jlimit (256, (int) maxTex, (int) std::round ((float) w * renderScale));
        const int rh = juce::jlimit (144, (int) maxTex, (int) std::round ((float) h * renderScale));
        if (rw == sceneW && rh == sceneH && sceneFbo.fbo != 0) return;

        freeTarget (sceneFbo); freeTarget (bloomA); freeTarget (bloomB);
        sceneW = rw; sceneH = rh;
        bloomW = juce::jmax (128, rw / 4);
        bloomH = juce::jmax (72, rh / 4);
        sceneFbo = makeTarget (sceneW, sceneH, GL_RGBA16F, GL_HALF_FLOAT, GL_LINEAR, GL_CLAMP_TO_EDGE);
        bloomA   = makeTarget (bloomW, bloomH, GL_RGBA16F, GL_HALF_FLOAT, GL_LINEAR, GL_CLAMP_TO_EDGE);
        bloomB   = makeTarget (bloomW, bloomH, GL_RGBA16F, GL_HALF_FLOAT, GL_LINEAR, GL_CLAMP_TO_EDGE);
    }

    void drawSim (int w, int h) override
    {
        ensureTargets (w, h);
        aspect = (float) w / (float) juce::jmax (1, h);

        pRay->use();
        bindTex (*pRay, "uAudio", 0, audioTex);
        pRay->setUniform ("uResRender", (GLfloat) sceneW, (GLfloat) sceneH);
        pRay->setUniform ("uT", t);
        pRay->setUniform ("uBass", bass);
        pRay->setUniform ("uMid", mid);
        pRay->setUniform ("uHigh", high);
        pRay->setUniform ("uLev", level);
        pRay->setUniform ("uHit", hitEnv);
        pRay->setUniform ("uRise", rise);
        pRay->setUniform ("uLfo1", lfo1);
        pRay->setUniform ("uLfo2", lfo2);
        pRay->setUniform ("uYaw", camYaw + t * 0.14f + lfo1 * 0.35f);
        pRay->setUniform ("uPitch", camPitch + 0.08f * std::sin (t * 0.19f) + lfo2 * 0.20f);
        pRay->setUniform ("uSwayX", swayX + 0.25f * std::sin (t * 0.6f));
        pRay->setUniform ("uSwayY", swayY + 0.20f * std::cos (t * 0.5f));
        pRay->setUniform ("uMorph", speciesMorph);
        pRay->setUniform ("uSpA", (GLint) species);
        pRay->setUniform ("uSpB", (GLint) targetSpecies);
        setFrameUniforms (*pRay, sceneW, sceneH);
        bindTarget (sceneFbo); drawQuad();

        pBloom->use();
        bindTex (*pBloom, "uS", 0, sceneFbo.tex);
        pBloom->setUniform ("uTx", 1.0f / (float) sceneW, 1.0f / (float) sceneH);
        bindTarget (bloomA); drawQuad();

        pBlur->use();
        bindTex (*pBlur, "uT", 0, bloomA.tex);
        pBlur->setUniform ("uDir", 1.65f / (float) bloomW, 0.0f);
        bindTarget (bloomB); drawQuad();

        bindTex (*pBlur, "uT", 0, bloomB.tex);
        pBlur->setUniform ("uDir", 0.0f, 1.65f / (float) bloomH);
        bindTarget (bloomA); drawQuad();

        bindScreen (w, h);
        pComp->use();
        bindTex (*pComp, "uScene", 0, sceneFbo.tex);
        bindTex (*pComp, "uBloom", 1, bloomA.tex);
        pComp->setUniform ("uLev", level);
        pComp->setUniform ("uHit", hitEnv);
        pComp->setUniform ("uRise", rise);
        pComp->setUniform ("uAsp", aspect);
        setFrameUniforms (*pComp, w, h);
        drawQuad();
    }

    int species = 0, targetSpecies = 0, sceneW = 0, sceneH = 0, bloomW = 0, bloomH = 0;
    float t = 0.0f, speciesMorph = 1.0f, camYaw = 0.0f, camPitch = 0.10f, velYaw = 0.0f, velPitch = 0.0f, swayX = 0.0f, swayY = 0.0f;
    double frameAvg = 1.0 / 60.0, scaleTimer = 0.0;
    float renderScale = 1.0f;
    Target sceneFbo, bloomA, bloomB;
    std::unique_ptr<juce::OpenGLShaderProgram> pRay, pBloom, pBlur, pComp;
};

//==============================================================================
// Aetherium: Wave-Membrane PDE + Native 4K Chromatic Caustics & Silk Aurora
//==============================================================================
class AetherGL : public GpuSim
{
public:
    explicit AetherGL (VizFeed& f, int gridWidth = 768) : GpuSim (f), targetMW (gridWidth) { start(); }
    ~AetherGL() override { stop(); }

private:
    bool createSim() override
    {
        using namespace juce::gl;
        GLint maxTex = 4096;
        glGetIntegerv (GL_MAX_TEXTURE_SIZE, &maxTex);
        MW = juce::jlimit (384, juce::jmin (1024, (int) maxTex), targetMW);
        MH = juce::jmax (216, (int) std::round ((float) MW / aspect));
        BW = juce::jmax (192, MW / 2);
        BH = juce::jmax (108, MH / 2);

        wave   = { makeTarget (MW, MH, GL_RGBA16F, GL_HALF_FLOAT, GL_LINEAR, GL_CLAMP_TO_EDGE),
                   makeTarget (MW, MH, GL_RGBA16F, GL_HALF_FLOAT, GL_LINEAR, GL_CLAMP_TO_EDGE) };
        bloomA = makeTarget (BW, BH, GL_RGBA16F, GL_HALF_FLOAT, GL_LINEAR, GL_CLAMP_TO_EDGE);
        bloomB = makeTarget (BW, BH, GL_RGBA16F, GL_HALF_FLOAT, GL_LINEAR, GL_CLAMP_TO_EDGE);

        const auto H = head();
        pImpulse = compile (H + R"(uniform sampler2D uW; uniform vec2 uPt; uniform float uR, uAmp, uAsp;
            void main(){
              vec2 p = vUv - uPt; p.x *= uAsp;
              float g = exp(-dot(p, p) / max(uR, 1e-6));
              vec4 st = texture(uW, vUv);
              st.r = clamp(st.r + g * uAmp, -2.5, 2.5);
              st.g = clamp(st.g + g * uAmp * 0.5, -2.5, 2.5);
              o = st;
            })");

        pWave = compile (H + R"(uniform sampler2D uW, uAudio; uniform vec2 uTx;
            uniform float uT, uBass, uMid, uRise, uLfo1, uLfo2, uC2, uDamp;
            void main(){
              vec4 c  = texture(uW, vUv);
              float L = texture(uW, vUv - vec2(uTx.x, 0.0)).r;
              float R = texture(uW, vUv + vec2(uTx.x, 0.0)).r;
              float B = texture(uW, vUv - vec2(0.0, uTx.y)).r;
              float T = texture(uW, vUv + vec2(0.0, uTx.y)).r;
              float lap = (L + R + B + T - 4.0 * c.r);

              // harmonic Chladni + live waveform excitation
              vec2 p = (vUv - 0.5) * 6.2831853;
              float m1 = 2.0 + floor(1.5 + 2.5 * uBass);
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

        pCausticBloom = compile (H + R"(uniform sampler2D uW; uniform vec2 uTx; uniform float uT, uHigh, uHit, uRise;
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

        pBlur = compile (H + R"(uniform sampler2D uT; uniform vec2 uDir;
            void main(){
              vec3 s = texture(uT, vUv).rgb * 0.227027;
              s += (texture(uT, vUv + uDir * 1.0).rgb + texture(uT, vUv - uDir * 1.0).rgb) * 0.1945946;
              s += (texture(uT, vUv + uDir * 2.0).rgb + texture(uT, vUv - uDir * 2.0).rgb) * 0.1216216;
              s += (texture(uT, vUv + uDir * 3.0).rgb + texture(uT, vUv - uDir * 3.0).rgb) * 0.054054;
              s += (texture(uT, vUv + uDir * 4.0).rgb + texture(uT, vUv - uDir * 4.0).rgb) * 0.016216;
              o = vec4(clamp(s, 0.0, 4.0), 1.0);
            })");

        pShow = compile (H + R"(uniform sampler2D uW, uB, uAudio; uniform vec2 uTx;
            uniform float uT, uBass, uMid, uHigh, uLev, uHit, uRise, uLfo1, uLfo2, uAsp, uMorph;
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
              // analytic 4K micro-cymatics blended over PDE curvature so zero grid artifacts appear
              vec2 ap = (p - 0.5) * vec2(uAsp, 1.0) * 18.0;
              float micro = 0.08 * cos(ap.x + uT * 0.4) * cos(ap.y - uT * 0.35);
              float denom = max(0.16, 1.0 + (lap * 11.0 + micro) * focal);
              return pow(clamp(0.95 / denom, 0.0, 3.8), 2.5);
            }

            vec3 renderMode(int mode, vec2 uv, vec2 grad, float curSp)
            {
              float focal = 1.15 + 0.85 * uRise + 0.55 * uLev;
              float dispAmt = (0.008 + 0.022 * uHigh + 0.018 * uHit) * (mode == 3 ? 1.5 : 1.0);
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

        return pImpulse && pWave && pCausticBloom && pBlur && pShow;
    }

    void releaseSim() override
    {
        for (auto* p : { &pImpulse, &pWave, &pCausticBloom, &pBlur, &pShow }) p->reset();
        freePair (wave);
        freeTarget (bloomA); freeTarget (bloomB);
    }

    void onReshuffle() override
    {
        crystalMode = targetMode;
        targetMode = (targetMode + 1) % 4;
        modeMorph = 0.0f;

        for (int i = 0; i < 4; ++i)
        {
            pImpulse->use();
            bindTex (*pImpulse, "uW", 0, wave.r().tex);
            pImpulse->setUniform ("uPt", 0.20f + 0.60f * rng.nextFloat(), 0.20f + 0.60f * rng.nextFloat());
            pImpulse->setUniform ("uR", 0.0022f);
            pImpulse->setUniform ("uAmp", 0.85f);
            pImpulse->setUniform ("uAsp", aspect);
            bindTarget (wave.w()); drawQuad(); wave.swap();
        }
    }

    void stepSim (float dt) override
    {
        t += dt;
        if (modeMorph < 1.0f)
        {
            modeMorph = juce::jmin (1.0f, modeMorph + dt * 0.72f);
            if (modeMorph >= 1.0f) crystalMode = targetMode;
        }

        for (const auto& d : consumeDrags())
        {
            pImpulse->use();
            bindTex (*pImpulse, "uW", 0, wave.r().tex);
            pImpulse->setUniform ("uPt", d.x, d.y);
            pImpulse->setUniform ("uR", 0.0014f);
            pImpulse->setUniform ("uAmp", 0.75f);
            pImpulse->setUniform ("uAsp", aspect);
            bindTarget (wave.w()); drawQuad(); wave.swap();
        }

        if (hit > 0.05f)
        {
            pImpulse->use();
            bindTex (*pImpulse, "uW", 0, wave.r().tex);
            pImpulse->setUniform ("uPt", 0.5f + 0.12f * lfo1, 0.5f + 0.12f * lfo2);
            pImpulse->setUniform ("uR", 0.0018f);
            pImpulse->setUniform ("uAmp", 1.1f * hit);
            pImpulse->setUniform ("uAsp", aspect);
            bindTarget (wave.w()); drawQuad(); wave.swap();
        }

        const float tx[2] { 1.0f / (float) MW, 1.0f / (float) MH };
        for (int s = 0; s < 2; ++s)
        {
            pWave->use();
            bindTex (*pWave, "uW", 0, wave.r().tex);
            bindTex (*pWave, "uAudio", 1, audioTex);
            pWave->setUniform ("uTx", tx[0], tx[1]);
            pWave->setUniform ("uT", t + (float) s * 0.008f);
            pWave->setUniform ("uBass", bass);
            pWave->setUniform ("uMid", mid);
            pWave->setUniform ("uRise", rise);
            pWave->setUniform ("uLfo1", lfo1);
            pWave->setUniform ("uLfo2", lfo2);
            pWave->setUniform ("uC2", 0.19f + 0.045f * rise);
            pWave->setUniform ("uDamp", 0.992f - 0.004f * high);
            bindTarget (wave.w()); drawQuad(); wave.swap();
        }
    }

    void drawSim (int w, int h) override
    {
        pCausticBloom->use();
        bindTex (*pCausticBloom, "uW", 0, wave.r().tex);
        pCausticBloom->setUniform ("uTx", 1.5f / (float) MW, 1.5f / (float) MH);
        pCausticBloom->setUniform ("uT", t);
        pCausticBloom->setUniform ("uHigh", high);
        pCausticBloom->setUniform ("uHit", hitEnv);
        pCausticBloom->setUniform ("uRise", rise);
        setFrameUniforms (*pCausticBloom, BW, BH);
        bindTarget (bloomA); drawQuad();

        pBlur->use();
        bindTex (*pBlur, "uT", 0, bloomA.tex);
        pBlur->setUniform ("uDir", 1.65f / (float) BW, 0.0f);
        bindTarget (bloomB); drawQuad();

        bindTex (*pBlur, "uT", 0, bloomB.tex);
        pBlur->setUniform ("uDir", 0.0f, 1.65f / (float) BH);
        bindTarget (bloomA); drawQuad();

        bindScreen (w, h);
        pShow->use();
        bindTex (*pShow, "uW", 0, wave.r().tex);
        bindTex (*pShow, "uB", 1, bloomA.tex);
        bindTex (*pShow, "uAudio", 2, audioTex);
        pShow->setUniform ("uTx", 1.0f / (float) MW, 1.0f / (float) MH);
        pShow->setUniform ("uT", t);
        pShow->setUniform ("uBass", bass);
        pShow->setUniform ("uMid", mid);
        pShow->setUniform ("uHigh", high);
        pShow->setUniform ("uLev", level);
        pShow->setUniform ("uHit", hitEnv);
        pShow->setUniform ("uRise", rise);
        pShow->setUniform ("uLfo1", lfo1);
        pShow->setUniform ("uLfo2", lfo2);
        pShow->setUniform ("uAsp", aspect);
        pShow->setUniform ("uMorph", modeMorph);
        pShow->setUniform ("uModeA", (GLint) crystalMode);
        pShow->setUniform ("uModeB", (GLint) targetMode);
        setFrameUniforms (*pShow, w, h);
        drawQuad();
    }

    int targetMW = 768, MW = 768, MH = 432, BW = 384, BH = 216, crystalMode = 0, targetMode = 0;
    float t = 0.0f, modeMorph = 1.0f;
    Pair wave;
    Target bloomA, bloomB;
    std::unique_ptr<juce::OpenGLShaderProgram> pImpulse, pWave, pCausticBloom, pBlur, pShow;
};
