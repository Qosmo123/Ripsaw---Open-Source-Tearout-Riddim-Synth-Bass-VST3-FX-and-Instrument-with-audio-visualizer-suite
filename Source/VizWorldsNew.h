#pragma once
#include "VizCore.h"

//==============================================================================
// World 6: Singularity (3D Raymarched Relativistic Black Hole & Accretion)
//   4 sub-modes: Gargantua Disk, Magnetar Pulsar, Quasar Jet, Binary Merger
//   Curved-spacetime photon bending, Einstein photon ring, Doppler-beamed
//   FBM plasma disk, lensed starfield, adaptive 4K + HDR bloom.
//==============================================================================
class SingularityWorld : public VizWorld
{
public:
    bool create (VizGL& gl) override
    {
        const auto H = gl.head();
        pRay = gl.compile (H + R"(uniform sampler2D uAudio; uniform vec2 uResRender;
            uniform float uT, uSub, uBass, uMid, uHigh, uLev, uKick, uSnare, uRise, uLfo1, uLfo2, uYaw, uPitch, uDist, uMorph;
            uniform int uModeA, uModeB;

            float hash3(vec3 p){ p = fract(p * 0.3183099 + 0.1); p *= 17.0; return fract(p.x * p.y * p.z * (p.x + p.y + p.z)); }
            float noise3(vec3 x){
              vec3 i = floor(x), f = fract(x); f = f * f * (3.0 - 2.0 * f);
              return mix(mix(mix(hash3(i), hash3(i + vec3(1,0,0)), f.x),
                             mix(hash3(i + vec3(0,1,0)), hash3(i + vec3(1,1,0)), f.x), f.y),
                         mix(mix(hash3(i + vec3(0,0,1)), hash3(i + vec3(1,0,1)), f.x),
                             mix(hash3(i + vec3(0,1,1)), hash3(i + vec3(1,1,1)), f.x), f.y), f.z);
            }
            float fbm3(vec3 p){
              float a = 0.5, s = 0.0;
              for (int i = 0; i < 4; i++){ s += a * noise3(p); p = p * 2.07 + vec3(7.1, 3.7, 5.3); a *= 0.5; }
              return s / 0.9375;
            }
            mat2 rot(float a){ float c = cos(a), s = sin(a); return mat2(c, -s, s, c); }
            float spec(float u){ return texture(uAudio, vec2(clamp(u, 0.01, 0.99), 0.25)).r; }

            vec3 starfield(vec3 dir)
            {
              vec3 bg = mix(vec3(0.005, 0.006, 0.014), uP3 * 0.04, 0.5 + 0.5 * dir.y);
              float neb = fbm3(dir * 2.8 + vec3(uT * 0.01));
              bg += mix(uP1, uP3, neb) * pow(neb, 2.2) * (0.14 + 0.18 * uLev);
              vec3 cell = floor(dir * 120.0);
              vec3 frac = fract(dir * 120.0) - 0.5;
              float r = hash3(cell);
              if (r > 0.93)
              {
                float d = length(frac);
                float tw = 0.55 + 0.45 * sin(uT * 2.5 + r * 80.0);
                float sp = smoothstep(0.28, 0.02, d) * tw * (0.4 + 1.2 * uHigh + 0.9 * uSnare);
                bg += mix(vec3(1.0), mix(uP0, uP1, fract(r * 17.3)), 0.45) * sp;
              }
              return bg;
            }

            vec3 evalSingularity(int mode, vec3 ro, vec3 rd)
            {
              float rsBase = (mode == 3 ? 0.52 : 0.72) * (1.0 + 0.16 * uSub + 0.08 * uKick);
              vec3 binOffset = mode == 3 ? vec3(cos(uT * 0.85) * 0.92, 0.0, sin(uT * 0.85) * 0.92) : vec3(0.0);

              vec3 pos = ro;
              vec3 dir = rd;
              vec3 accum = vec3(0.0);
              float trans = 1.0;
              bool swallowed = false;
              float minDist = 100.0;

              float jetStr = (mode == 2 ? 1.35 : (mode == 1 ? 0.75 : 0.22)) + 0.45 * uRise;
              float diskThin = mode == 1 ? 0.055 : 0.095;
              float diskOuter = mode == 0 ? 4.4 : (mode == 3 ? 4.8 : 3.6);

              for (int i = 0; i < 80; i++)
              {
                float r1 = length(pos - binOffset);
                float r2 = mode == 3 ? length(pos + binOffset) : 100.0;
                float rMin = min(r1, r2);
                minDist = min(minDist, rMin);
                if (rMin < rsBase) { swallowed = true; break; }
                if (length(pos) > 13.0) break;

                // curved-spacetime gravitational deflection
                float stepLen = clamp(rMin * 0.13, 0.04, 0.36);
                vec3 accel = -(pos - binOffset) * (1.35 * rsBase * rsBase / max(r1 * r1 * r1, 0.08));
                if (mode == 3)
                  accel -= (pos + binOffset) * (1.35 * rsBase * rsBase / max(r2 * r2 * r2, 0.08));
                dir = normalize(dir + accel * stepLen);

                // equatorial accretion disk volume
                float hDist = abs(pos.y);
                float rad = length(pos.xz);
                if (hDist < diskThin * 2.4 && rad > rsBase * 1.35 && rad < diskOuter)
                {
                  float rNorm = clamp((rad - rsBase * 1.35) / (diskOuter - rsBase * 1.35), 0.0, 1.0);
                  float ang = atan(pos.z, pos.x);
                  float spin = uT * (1.2 + 1.4 * uBass) / (0.4 + rad * 0.65);
                  vec3 sampleP = vec3(cos(ang + spin) * rad * 1.4, pos.y * 6.0, sin(ang + spin) * rad * 1.4);
                  float fil = fbm3(sampleP + vec3(0.0, uT * 0.35, 0.0));
                  float rings = 0.65 + 0.35 * sin(rad * 12.0 - uT * 2.2 - fil * 4.0);
                  float spBand = spec(fract(rNorm * 0.85 + 0.08));
                  float vertical = exp(-hDist * hDist / (diskThin * diskThin));
                  float radialEnv = smoothstep(0.0, 0.14, rNorm) * (1.0 - smoothstep(0.45, 1.0, rNorm));
                  float density = vertical * radialEnv * (0.35 + 0.95 * fil) * rings * (0.65 + 0.95 * uBass + 0.75 * spBand);

                  // relativistic Doppler beaming (approaching side brighter)
                  vec3 tangent = normalize(vec3(-pos.z, 0.0, pos.x) + vec3(1e-5));
                  float doppler = clamp(1.0 + 0.55 * dot(tangent, -dir), 0.45, 1.75);
                  vec3 hotCol = mix(mix(uP2, vec3(1.0, 0.97, 0.92), 0.45), mix(uP0, uP1, rNorm), smoothstep(0.05, 0.72, rNorm));
                  accum += trans * hotCol * density * doppler * stepLen * (1.35 + 0.85 * uLev + 0.75 * uKick);
                  trans *= exp(-density * stepLen * 0.65);
                }

                // polar relativistic jets & magnetar arcs
                float axisR = length(pos.xz);
                float absY = abs(pos.y);
                if (absY > rsBase * 0.8 && axisR < 0.85 + absY * 0.28)
                {
                  float jetW = 0.12 + absY * (mode == 2 ? 0.14 : 0.24);
                  float jetCore = exp(-axisR * axisR / (jetW * jetW));
                  float helix = 0.5 + 0.5 * sin(absY * 5.0 - uT * 4.5 + atan(pos.z, pos.x) * 2.0 + uMid * 3.0);
                  float jDens = jetCore * exp(-absY * 0.38) * (0.45 + 0.55 * helix) * jetStr * (0.25 + 0.85 * uMid + 0.65 * uSnare);
                  vec3 jCol = mix(uP1, uP3, clamp(absY * 0.25, 0.0, 1.0));
                  accum += trans * jCol * jDens * stepLen * 0.85;
                }

                // magnetar dipole corona arcs
                if (mode == 1)
                {
                  float theta = atan(length(pos.xz), pos.y);
                  float rDip = 2.1 * pow(sin(theta), 2.0);
                  float arcD = abs(length(pos) - rDip);
                  float arc = exp(-arcD * 18.0) * (0.5 + 0.5 * sin(atan(pos.z, pos.x) * 6.0 + uT * 3.0));
                  accum += trans * mix(uP1, uP2, 0.5) * arc * (0.12 + 0.65 * uSnare + 0.45 * uHigh) * stepLen;
                }

                pos += dir * stepLen;
                if (trans < 0.02) break;
              }

              // Einstein photon ring glow hugging the Schwarzschild horizon
              // (only rays that escape: a swallowed ray's minDist is inside the horizon and would read as "on the ring")
              float photonRing = swallowed ? 0.0 : exp(-pow(minDist - rsBase * 1.06, 2.0) * 140.0);
              accum += mix(uP2, vec3(1.0, 0.96, 0.90), 0.55) * photonRing * (0.85 + 0.95 * uKick + 0.55 * uHigh + 0.5 * uRise);

              // expanding coronal shockwave on kicks
              float shockR = rsBase * 1.2 + (1.0 - uKick) * 2.8;
              float shock = exp(-pow(length(cross(ro, rd)) - shockR, 2.0) * 28.0) * uKick;
              accum += mix(uP0, uP1, 0.5) * shock * 0.42;

              vec3 bg = swallowed ? vec3(0.0) : starfield(dir);
              return bg * trans + accum;
            }

            void main()
            {
              float asp = uResRender.x / max(1.0, uResRender.y);
              // fit the shorter side, so a tall window shows the whole hole instead of a close-up
              vec2 p = (vUv - 0.5) * vec2(asp, 1.0) / min(asp, 1.0);

              vec3 ro = vec3(0.0, 0.55, -uDist);
              vec3 rd = normalize(vec3(p, 1.45));
              ro.yz = rot(uPitch) * ro.yz; rd.yz = rot(uPitch) * rd.yz;
              ro.xz = rot(uYaw) * ro.xz;   rd.xz = rot(uYaw) * rd.xz;

              vec3 col = evalSingularity(uModeA, ro, rd);
              if (uMorph < 0.999)
              {
                vec3 colB = evalSingularity(uModeB, ro, rd);
                float mm = uMorph * uMorph * (3.0 - 2.0 * uMorph);
                col = mix(col, colB, mm);
              }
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
              vec3 g = max(c, vec3(0.0)) * smoothstep(0.20, 1.05, l);
              o = vec4(clamp(g, 0.0, 4.0), 1.0);
            })");

        pComp = gl.compile (H + R"(uniform sampler2D uScene, uBloom; uniform float uLev, uHit, uRise, uAsp;
            void main(){
              vec2 q = vUv - 0.5;
              vec2 disp = q * (0.0045 * uHit);
              vec3 sc = vec3(texture(uScene, vUv + disp).r, texture(uScene, vUv).g, texture(uScene, vUv - disp).b);
              vec3 bl = texture(uBloom, vUv).rgb;
              vec3 col = sc + bl * (0.55 + 0.25 * uLev + 0.32 * uHit + 0.20 * uRise);
              vec2 vq = q; vq.x *= uAsp * 0.75;
              col *= 1.0 - dot(vq, vq) * 0.22;
              float l = dot(col, vec3(0.2126, 0.7152, 0.0722));
              float ml = 1.0 - exp(-l * 1.35);
              vec3 hueCol = (col / (l + 1e-4)) * ml;
              col = mix(hueCol, 1.0 - exp(-col * 1.35), smoothstep(0.8, 2.5, l) * 0.45);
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
        if (immediate) { modeA = modeB = next; morph = 1.0f; return; }
        if (next == modeB) return;
        modeA = modeB;
        modeB = next;
        morph = 0.0f;
    }
    int getSubMode() const override { return modeB; }
    int numSubModes() const override { return 4; }
    void onWheel (float delta) override { camDist = juce::jlimit (3.2f, 7.2f, camDist - delta * 0.30f); }

    void step (VizGL&, float dt, const std::vector<VizDrag>& drags) override
    {
        t += dt;
        for (const auto& d : drags)
        {
            velYaw += d.dx * 11.0f;
            velPitch -= d.dy * 8.5f;
        }
        camYaw += velYaw * dt;
        camPitch = juce::jlimit (-0.95f, 0.95f, camPitch + velPitch * dt);
        velYaw *= std::exp (-dt * 4.5f);
        velPitch *= std::exp (-dt * 4.5f);

        if (morph < 1.0f)
        {
            morph = juce::jmin (1.0f, morph + dt * 0.65f);
            if (morph >= 1.0f) modeA = modeB;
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
        pRay->setUniform ("uYaw", camYaw + t * 0.08f + a.lfo1 * 0.25f);
        pRay->setUniform ("uPitch", camPitch + 0.08f * std::sin (t * 0.14f) + a.lfo2 * 0.18f);
        pRay->setUniform ("uDist", camDist);
        pRay->setUniform ("uMorph", morph);
        pRay->setUniform ("uModeA", (GLint) modeA);
        pRay->setUniform ("uModeB", (GLint) modeB);
        gl.setFrameUniforms (*pRay, sceneW, sceneH);
        gl.bindTarget (sceneFbo); gl.drawQuad();

        pBloom->use();
        gl.bindTex (*pBloom, "uS", 0, sceneFbo.tex);
        pBloom->setUniform ("uTx", 1.0f / (float) sceneW, 1.0f / (float) sceneH);
        gl.setFrameUniforms (*pBloom, bloomW, bloomH);
        gl.bindTarget (bloomA); gl.drawQuad();

        gl.blurBloom (bloomA, bloomB, 1.75f);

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
    int modeA = 0, modeB = 0, sceneW = 0, sceneH = 0, bloomW = 0, bloomH = 0;
    float t = 0.0f, morph = 1.0f, camYaw = 0.25f, camPitch = 0.20f, velYaw = 0.0f, velPitch = 0.0f, camDist = 5.8f;
    VizTarget sceneFbo, bloomA, bloomB;
    std::unique_ptr<juce::OpenGLShaderProgram> pRay, pBloom, pComp;
};

//==============================================================================
// World 7: Hyper-Fractal Cathedral (3D Raymarched Morphing Sacred Geometry)
//   4 sub-modes: Mandelbulb, Apollonian Cathedral, Menger Vault, Kleinian Portal
//   Volumetric god-rays, orbit-trap iridescence, adaptive 4K + HDR bloom.
//==============================================================================
class HyperFractalWorld : public VizWorld
{
public:
    bool create (VizGL& gl) override
    {
        const auto H = gl.head();
        pRay = gl.compile (H + R"(uniform sampler2D uAudio; uniform vec2 uResRender;
            uniform float uT, uSub, uBass, uMid, uHigh, uLev, uKick, uSnare, uRise, uLfo1, uLfo2, uYaw, uPitch, uDist, uMorph;
            uniform int uFracA, uFracB;

            mat2 rot(float a){ float c = cos(a), s = sin(a); return mat2(c, -s, s, c); }
            float spec(float u){ return texture(uAudio, vec2(clamp(u, 0.01, 0.99), 0.25)).r; }

            // returns vec2(distanceEstimator, orbitTrap)
            vec2 deMandelbulb(vec3 p)
            {
              vec3 q = p * 1.12;
              float bnd = length(q) - 1.38;
              if (bnd > 0.25) return vec2(bnd / 1.12, 1.0);
              vec3 z = q;
              float dr = 1.0, r = 0.0, trap = 1e5;
              float power = 8.0 + 0.30 * sin(uT * 0.16) + 0.22 * uSub;
              for (int i = 0; i < 9; i++)
              {
                r = length(z);
                if (r > 2.0) break;
                trap = min(trap, abs(z.y) + 0.3 * abs(z.x));
                float theta = acos(clamp(z.z / max(r, 1e-5), -1.0, 1.0));
                float phi = atan(z.y, z.x);
                dr = pow(max(r, 1e-4), power - 1.0) * power * dr + 1.0;
                float zr = pow(r, power);
                theta = theta * power + uMid * 0.08;
                phi = phi * power + uT * 0.06 + uLfo1 * 0.14;
                z = zr * vec3(sin(theta) * cos(phi), sin(phi) * sin(theta), cos(theta)) + q;
              }
              return vec2((0.5 * log(max(r, 1e-4)) * r / max(dr, 1e-4)) / 1.12, clamp(trap * 0.65, 0.0, 1.0));
            }

            vec2 deApollonian(vec3 p)
            {
              float bound = length(p) - 1.12;
              float bnd = length(p) - 1.40;
              if (bnd > 0.25) return vec2(bnd, 1.0);
              vec3 q = p;
              q.xz = rot(uT * 0.08 + uLfo1 * 0.14) * q.xz;
              q.xy = rot(uT * 0.05) * q.xy;
              float scale = 1.0, trap = 1e5;
              float foldK = 1.26 + 0.06 * sin(uT * 0.22) + 0.06 * uBass;
              for (int i = 0; i < 8; i++)
              {
                q = -1.0 + 2.0 * fract(0.5 * q + 0.5);
                float r2 = dot(q, q);
                trap = min(trap, r2);
                float k = foldK / max(r2, 0.14);
                q *= k; scale *= k;
              }
              float arch = (min(length(q.xy), min(length(q.yz), length(q.xz))) - 0.20) / max(scale, 1e-4);
              return vec2(max(arch, bound), clamp(trap * 0.85, 0.0, 1.0));
            }

            vec2 deMenger(vec3 p)
            {
              float bnd = length(p) - 1.55;
              if (bnd > 0.25) return vec2(bnd, 1.0);
              vec3 q = p;
              q.xz = rot(uT * 0.10 + uLfo1 * 0.15) * q.xz;
              q.xy = rot(0.28 + 0.10 * sin(uT * 0.14) + uMid * 0.12) * q.xy;
              q /= 0.78;
              float s = 1.0, trap = 1e5;
              vec3 b = abs(q) - 1.0;
              float d = (length(max(b, 0.0)) + min(max(b.x, max(b.y, b.z)), 0.0)) - 0.015;
              for (int m = 0; m < 5; m++)
              {
                vec3 a = mod(q * s, 2.0) - 1.0;
                s *= 3.0;
                vec3 r = abs(1.0 - 3.0 * abs(a));
                trap = min(trap, dot(r, r) * 0.12);
                float da = max(r.x, r.y);
                float db = max(r.y, r.z);
                float dc = max(r.z, r.x);
                float c = (min(da, min(db, dc)) - 1.0) / s;
                d = max(d, c);
              }
              return vec2(d * 0.78, clamp(trap, 0.0, 1.0));
            }

            vec2 deKleinian(vec3 p)
            {
              float bnd = length(p) - 1.55;
              if (bnd > 0.25) return vec2(bnd, 1.0);
              vec3 q = p;
              q.xz = rot(uT * 0.11 + uLfo2 * 0.16) * q.xz;
              q.yz = rot(0.32 + 0.08 * sin(uT * 0.13)) * q.yz;
              float scale = 1.0, trap = 1e5;
              float ang1 = 0.42 + 0.05 * sin(uT * 0.18) + 0.04 * uBass;
              float ang2 = -0.28 + 0.04 * cos(uT * 0.15) + 0.04 * uMid;
              vec3 offset = vec3(1.02, 0.86, 0.68);
              for (int i = 0; i < 10; i++)
              {
                q = abs(q);
                if (q.x < q.y) q.xy = q.yx;
                if (q.x < q.z) q.xz = q.zx;
                if (q.y < q.z) q.yz = q.zy;
                q.xy = rot(ang1) * q.xy;
                q.yz = rot(ang2) * q.yz;
                q = q * 2.0 - offset;
                scale *= 2.0;
                trap = min(trap, dot(q, q));
              }
              float d = (length(q) - 0.92) / scale;
              return vec2(d, clamp(trap * 0.45, 0.0, 1.0));
            }

            vec2 mapFrac(vec3 p, int id)
            {
              if (id == 0) return deMandelbulb(p);
              if (id == 1) return deApollonian(p);
              if (id == 2) return deMenger(p);
              return deKleinian(p);
            }

            vec2 mapScene(vec3 p)
            {
              vec2 a = mapFrac(p, uFracA);
              if (uMorph >= 0.999) return a;
              vec2 b = mapFrac(p, uFracB);
              float mm = uMorph * uMorph * (3.0 - 2.0 * uMorph);
              return mix(a, b, mm);
            }

            vec3 calcNormal(vec3 p, float eps)
            {
              vec2 k = vec2(1.0, -1.0) * eps;
              return normalize(k.xyy * mapScene(p + k.xyy).x + k.yyx * mapScene(p + k.yyx).x +
                               k.yxy * mapScene(p + k.yxy).x + k.xxx * mapScene(p + k.xxx).x);
            }

            void main()
            {
              float asp = uResRender.x / max(1.0, uResRender.y);
              vec2 uv = (vUv - 0.5) * vec2(asp, 1.0);

              vec3 ro = vec3(0.0, 0.0, -uDist);
              vec3 rd = normalize(vec3(uv, 1.85));
              ro.yz = rot(uPitch) * ro.yz; rd.yz = rot(uPitch) * rd.yz;
              ro.xz = rot(uYaw) * ro.xz;   rd.xz = rot(uYaw) * rd.xz;

              float tt = 0.0, glow = 0.0;
              bool hit = false;
              float trap = 0.0;
              for (int i = 0; i < 112; i++)
              {
                vec3 p = ro + rd * tt;
                vec2 res = mapScene(p);
                float d = res.x;
                trap = res.y;
                glow += exp(-abs(d) * 55.0) * 0.0045;
                if (abs(d) < 0.00045 * (1.0 + tt * 0.35)) { hit = true; break; }
                tt += d * 0.78;
                if (tt > 14.0) break;
              }

              vec3 col = mix(vec3(0.006, 0.008, 0.016), uP3 * 0.04, 0.5 + 0.5 * rd.y);
              vec3 haloCol = mix(uP0, uP1, 0.5);
              col += haloCol * glow * (0.35 + 0.35 * uKick + 0.25 * uRise);

              if (hit)
              {
                vec3 pos = ro + rd * tt;
                vec3 n = calcNormal(pos, max(0.0005, 0.0006 * tt));
                float nv = clamp(dot(n, -rd), 0.0, 1.0);
                float fres = pow(1.0 - nv, 3.4);

                // 4-tap multi-scale AO
                float ao = 1.0;
                ao -= clamp((0.025 - mapScene(pos + n * 0.025).x) * 8.0, 0.0, 0.25);
                ao -= clamp((0.070 - mapScene(pos + n * 0.070).x) * 4.5, 0.0, 0.25);
                ao -= clamp((0.160 - mapScene(pos + n * 0.160).x) * 2.5, 0.0, 0.22);
                ao -= clamp((0.320 - mapScene(pos + n * 0.320).x) * 1.2, 0.0, 0.18);
                ao = clamp(ao, 0.12, 1.0);

                vec3 L1 = normalize(vec3(-0.48, 0.76, -0.45));
                vec3 L2 = normalize(vec3( 0.65, -0.30, -0.55));
                vec3 H1 = normalize(L1 - rd);
                float dif = max(dot(n, L1), 0.0);
                float fill = max(dot(n, L2), 0.0);
                float sp = pow(max(dot(n, H1), 0.0), 128.0);

                float spBand = spec(fract(trap + uT * 0.04));
                vec3 palCol = mix(uP0, uP1, trap);
                palCol = mix(palCol, uP2, smoothstep(0.25, 0.9, spBand));
                vec3 rimCol = mix(uP1, uP2, smoothstep(0.2, 0.9, spBand));

                vec3 surf = palCol * (0.10 + 0.68 * dif) * ao + mix(palCol, uP3, 0.5) * (0.14 * fill * ao);
                surf += rimCol * fres * (0.65 + 0.35 * uHigh + 0.35 * uSnare);
                surf += vec3(1.0, 0.98, 0.96) * sp * (0.55 + 0.35 * uHigh);
                surf += uP0 * glow * (0.18 + 0.25 * uKick + 0.18 * uRise);

                float fog = exp(-tt * 0.14);
                col = mix(col, surf, fog);
              }

              o = vec4(clamp(col, 0.0, 5.0), 1.0);
            })");

        pBloom = gl.compile (H + R"(uniform sampler2D uS; uniform vec2 uTx;
            void main(){
              vec3 c = 0.25 * (
                texture(uS, vUv + vec2(-uTx.x, -uTx.y)).rgb +
                texture(uS, vUv + vec2( uTx.x, -uTx.y)).rgb +
                texture(uS, vUv + vec2(-uTx.x,  uTx.y)).rgb +
                texture(uS, vUv + vec2( uTx.x,  uTx.y)).rgb);
              float l = dot(max(c, vec3(0.0)), vec3(0.2126, 0.7152, 0.0722));
              vec3 g = max(c, vec3(0.0)) * smoothstep(0.60, 1.40, l);
              o = vec4(clamp(g, 0.0, 3.0), 1.0);
            })");

        pComp = gl.compile (H + R"(uniform sampler2D uScene, uBloom; uniform float uLev, uHit, uRise, uAsp;
            void main(){
              vec2 q = vUv - 0.5;
              vec2 disp = q * (0.0025 * uHit);
              vec3 sc = vec3(texture(uScene, vUv + disp).r, texture(uScene, vUv).g, texture(uScene, vUv - disp).b);
              vec3 bl = texture(uBloom, vUv).rgb;
              vec3 col = sc + bl * (0.24 + 0.12 * uLev + 0.14 * uHit + 0.10 * uRise);
              vec2 vq = q; vq.x *= uAsp * 0.75;
              col *= 1.0 - dot(vq, vq) * 0.26;
              col = (col * (2.51 * col + 0.03)) / (col * (2.43 * col + 0.59) + 0.14);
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
        if (immediate) { fracA = fracB = next; morph = 1.0f; return; }
        if (next == fracB) return;
        fracA = fracB;
        fracB = next;
        morph = 0.0f;
    }
    int getSubMode() const override { return fracB; }
    int numSubModes() const override { return 4; }
    void onWheel (float delta) override { camDist = juce::jlimit (2.2f, 5.8f, camDist - delta * 0.22f); }

    void step (VizGL&, float dt, const std::vector<VizDrag>& drags) override
    {
        t += dt;
        for (const auto& d : drags)
        {
            velYaw += d.dx * 10.0f;
            velPitch -= d.dy * 8.0f;
        }
        camYaw += velYaw * dt;
        camPitch = juce::jlimit (-1.1f, 1.1f, camPitch + velPitch * dt);
        velYaw *= std::exp (-dt * 4.5f);
        velPitch *= std::exp (-dt * 4.5f);

        if (morph < 1.0f)
        {
            morph = juce::jmin (1.0f, morph + dt * 0.62f);
            if (morph >= 1.0f) fracA = fracB;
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
        pRay->setUniform ("uYaw", camYaw + t * 0.11f + a.lfo1 * 0.3f);
        pRay->setUniform ("uPitch", camPitch + 0.14f * std::sin (t * 0.17f) + a.lfo2 * 0.22f);
        pRay->setUniform ("uDist", camDist);
        pRay->setUniform ("uMorph", morph);
        pRay->setUniform ("uFracA", (GLint) fracA);
        pRay->setUniform ("uFracB", (GLint) fracB);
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
    int fracA = 0, fracB = 0, sceneW = 0, sceneH = 0, bloomW = 0, bloomH = 0;
    float t = 0.0f, morph = 1.0f, camYaw = 0.3f, camPitch = 0.18f, velYaw = 0.0f, velPitch = 0.0f, camDist = 3.65f;
    VizTarget sceneFbo, bloomA, bloomB;
    std::unique_ptr<juce::OpenGLShaderProgram> pRay, pBloom, pComp;
};

//==============================================================================
// World 8: Morphogenesis (GPU Gray-Scott Reaction-Diffusion PDE + 3D Specular)
//   4 chemical regimes: Brain Coral, Mitosis, Labyrinth, Volcanic Veins
//   9-point isotropic Laplacian, audio-reactive feed/kill + growth front glow,
//   Sobel 3D glossy subsurface shading + HDR bloom.
//==============================================================================
class MorphogenesisWorld : public VizWorld
{
public:
    bool create (VizGL& gl) override
    {
        using namespace juce::gl;
        GLint maxTex = 4096;
        glGetIntegerv (GL_MAX_TEXTURE_SIZE, &maxTex);
        const int targetW = gl.quality == VizQuality::Standalone4K ? 1024 : 768;
        GW = juce::jlimit (384, juce::jmin (1024, (int) maxTex), targetW);
        GH = juce::jmax (216, (int) std::round ((float) GW / gl.aspect));
        BW = juce::jmax (192, GW / 2);
        BH = juce::jmax (108, GH / 2);

        const auto init = seedChemicals (gl);
        chem   = { gl.makeTarget (GW, GH, GL_RGBA16F, GL_FLOAT, GL_LINEAR, GL_REPEAT, init.data()),
                   gl.makeTarget (GW, GH, GL_RGBA16F, GL_FLOAT, GL_LINEAR, GL_REPEAT, init.data()) };
        bloomA = gl.makeTarget (BW, BH, GL_RGBA16F, GL_HALF_FLOAT, GL_LINEAR, GL_CLAMP_TO_EDGE);
        bloomB = gl.makeTarget (BW, BH, GL_RGBA16F, GL_HALF_FLOAT, GL_LINEAR, GL_CLAMP_TO_EDGE);

        const auto H = gl.head();
        pSeed = gl.compile (H + R"(uniform sampler2D uC; uniform vec2 uPt; uniform float uR, uAmp, uAsp;
            void main(){
              vec2 p = vUv - uPt; p.x *= uAsp;
              float g = exp(-dot(p, p) / max(uR, 1e-6));
              vec4 st = texture(uC, vUv);
              st.r = clamp(st.r - g * uAmp * 0.45, 0.0, 1.0);
              st.g = clamp(st.g + g * uAmp, 0.0, 1.0);
              st.a = clamp(st.a + g * uAmp, 0.0, 2.0);
              o = st;
            })");

        pStep = gl.compile (H + R"(uniform sampler2D uC; uniform vec2 uTx;
            uniform float uF, uK, uT, uSub, uBass, uMid, uHigh, uRise;
            void main(){
              vec4 c  = texture(uC, vUv);
              vec2 cL = texture(uC, vUv - vec2(uTx.x, 0.0)).rg;
              vec2 cR = texture(uC, vUv + vec2(uTx.x, 0.0)).rg;
              vec2 cB = texture(uC, vUv - vec2(0.0, uTx.y)).rg;
              vec2 cT = texture(uC, vUv + vec2(0.0, uTx.y)).rg;
              vec2 cTL = texture(uC, vUv + vec2(-uTx.x,  uTx.y)).rg;
              vec2 cTR = texture(uC, vUv + vec2( uTx.x,  uTx.y)).rg;
              vec2 cBL = texture(uC, vUv + vec2(-uTx.x, -uTx.y)).rg;
              vec2 cBR = texture(uC, vUv + vec2( uTx.x, -uTx.y)).rg;

              // 9-point isotropic Laplacian
              vec2 lap = (cL + cR + cB + cT) * 0.2 + (cTL + cTR + cBL + cBR) * 0.05 - c.rg;
              float u = c.r, v = c.g;
              float uvv = u * v * v;
              float f = clamp(uF + 0.0055 * (uSub + uBass - 0.35) + 0.003 * sin(vUv.x * 6.283 + uT * 0.2), 0.012, 0.085);
              float k = clamp(uK - 0.0035 * uMid + 0.002 * uHigh - 0.002 * uRise, 0.042, 0.072);
              float du = 1.0 * lap.r - uvv + f * (1.0 - u);
              float dv = 0.5 * lap.g + uvv - (f + k) * v;
              float nu = clamp(u + du, 0.0, 1.0);
              float nv = clamp(v + dv, 0.0, 1.0);
              if (isnan(nu) || isinf(nu) || isnan(nv) || isinf(nv)) { nu = 1.0; nv = 0.0; }
              float growth = mix(c.b, clamp(abs(dv) * 28.0, 0.0, 1.5), 0.16);
              float heat = c.a * 0.96;
              o = vec4(nu, nv, growth, heat);
            })");

        pBloom = gl.compile (H + R"(uniform sampler2D uC; uniform vec2 uTx; uniform float uHit;
            void main(){
              vec4 c = 0.25 * (
                texture(uC, vUv + vec2(-uTx.x, -uTx.y)) +
                texture(uC, vUv + vec2( uTx.x, -uTx.y)) +
                texture(uC, vUv + vec2(-uTx.x,  uTx.y)) +
                texture(uC, vUv + vec2( uTx.x,  uTx.y)));
              vec3 col = uP0 * c.b * 0.9 + uP2 * pow(c.g, 1.5) * (0.45 + 0.55 * uHit) + uP1 * c.a * 0.35;
              float l = dot(col, vec3(0.2126, 0.7152, 0.0722));
              vec3 g = col * smoothstep(0.12, 0.85, l);
              o = vec4(clamp(g, 0.0, 4.0), 1.0);
            })");

        pShow = gl.compile (H + R"(uniform sampler2D uC, uB, uAudio; uniform vec2 uTx;
            uniform float uT, uLev, uHit, uSnare, uRise, uAsp;
            float hAt(vec2 uv){ return texture(uC, uv).g; }
            void main(){
              vec4 st = texture(uC, vUv);
              vec2 s1 = uTx * 1.3;
              float hTL = hAt(vUv + vec2(-s1.x,  s1.y)), hT = hAt(vUv + vec2(0.0,  s1.y)), hTR = hAt(vUv + vec2( s1.x,  s1.y));
              float hL  = hAt(vUv + vec2(-s1.x,  0.0)),                                      hR  = hAt(vUv + vec2( s1.x,  0.0));
              float hBL = hAt(vUv + vec2(-s1.x, -s1.y)), hB = hAt(vUv + vec2(0.0, -s1.y)), hBR = hAt(vUv + vec2( s1.x, -s1.y));
              vec2 grad = vec2((hTR + 2.0*hR + hBR) - (hTL + 2.0*hL + hBL),
                               (hTL + 2.0*hT + hTR) - (hBL + 2.0*hB + hBR)) * 0.25;
              vec3 n = normalize(vec3(-grad.x * 5.2, -grad.y * 5.2, 0.26));

              vec3 L1 = normalize(vec3(-0.45, 0.58, 0.68));
              vec3 L2 = normalize(vec3( 0.60, -0.45, 0.58));
              vec3 H1 = normalize(L1 + vec3(0.0, 0.0, 1.0));
              float dif1 = max(dot(n, L1), 0.0);
              float dif2 = max(dot(n, L2), 0.0);
              float spec1 = pow(max(dot(n, H1), 0.0), 92.0);
              float fres = pow(1.0 - max(n.z, 0.0), 2.5);

              float morphV = clamp(st.g * 1.45, 0.0, 1.0);
              float front = clamp(st.b * 1.25, 0.0, 1.0);
              float spBand = texture(uAudio, vec2(clamp(morphV, 0.02, 0.98), 0.25)).r;

              vec3 bioBase = mix(uP3 * 0.14, mix(uP0, uP1, 0.5 + 0.5 * sin(morphV * 4.0 + uT * 0.15)), smoothstep(0.06, 0.68, morphV));
              vec3 lit = bioBase * (0.35 + 0.78 * dif1 + 0.28 * dif2);
              lit += mix(uP1, uP2, 0.5) * front * (0.55 + 0.95 * uLev + 0.75 * uHit + 0.45 * uRise);
              lit += uP2 * st.a * (0.35 + 0.55 * uHit);
              lit += mix(uP0, vec3(1.0), 0.35) * fres * (0.28 + 0.55 * spBand + 0.45 * uSnare) * smoothstep(0.08, 0.4, morphV);
              lit += vec3(1.0, 0.98, 0.95) * spec1 * 0.48 * smoothstep(0.10, 0.55, morphV);

              vec2 q = vUv - 0.5; q.x *= uAsp * 0.85;
              vec3 col = vec3(0.010, 0.012, 0.020) + lit + texture(uB, vUv).rgb * (0.50 + 0.35 * uLev + 0.40 * uHit + 0.25 * uRise);
              col *= 1.0 - dot(q, q) * 0.26;
              float l = dot(col, vec3(0.2126, 0.7152, 0.0722));
              float ml = 1.0 - exp(-l * 1.45);
              vec3 hueCol = (col / (l + 1e-4)) * ml;
              col = mix(hueCol, 1.0 - exp(-col * 1.45), smoothstep(0.75, 2.3, l) * 0.42);
              o = vec4(frameMask(clamp(col, 0.0, 1.0), vUv), 1.0);
            })");

        return pSeed && pStep && pBloom && pShow;
    }

    void release (VizGL& gl) override
    {
        pSeed.reset(); pStep.reset(); pBloom.reset(); pShow.reset();
        gl.freePair (chem);
        gl.freeTarget (bloomA); gl.freeTarget (bloomB);
    }

    void setSubMode (int idx, bool immediate) override
    {
        regime = juce::jlimit (0, 3, idx);
        static const float feeds[4] { 0.0545f, 0.0367f, 0.0290f, 0.0210f };
        static const float kills[4] { 0.0620f, 0.0649f, 0.0570f, 0.0510f };
        targetF = feeds[regime];
        targetK = kills[regime];
        if (immediate) { curF = targetF; curK = targetK; }
        else           { needBurst = true; }
    }
    int getSubMode() const override { return regime; }
    int numSubModes() const override { return 4; }

    void step (VizGL& gl, float dt, const std::vector<VizDrag>& drags) override
    {
        t += dt;
        const float rate = 1.0f - std::exp (-dt * 1.5f);
        curF += rate * (targetF - curF);
        curK += rate * (targetK - curK);

        if (needBurst)
        {
            needBurst = false;
            for (int i = 0; i < 4; ++i)
                splatSeed (gl, 0.22f + 0.56f * gl.rng.nextFloat(), 0.22f + 0.56f * gl.rng.nextFloat(), 0.0012f, 0.85f);
        }

        for (const auto& d : drags)
            splatSeed (gl, d.x, d.y, 0.0008f, 0.95f);

        const auto& a = gl.audio;
        if (a.kickHit > 0.08f)
        {
            const float ang = gl.rng.nextFloat() * 6.28318f;
            const float rad = 0.05f + 0.16f * gl.rng.nextFloat();
            splatSeed (gl, 0.5f + std::cos (ang) * rad / gl.aspect, 0.5f + std::sin (ang) * rad, 0.00065f, 0.85f * a.kickHit);
        }

        const int iters = gl.quality == VizQuality::Standalone4K ? 10 : 8;
        pStep->use();
        pStep->setUniform ("uTx", 1.0f / (float) GW, 1.0f / (float) GH);
        pStep->setUniform ("uF", curF);
        pStep->setUniform ("uK", curK);
        pStep->setUniform ("uT", t);
        pStep->setUniform ("uSub", a.sub);
        pStep->setUniform ("uBass", a.bass);
        pStep->setUniform ("uMid", a.mid);
        pStep->setUniform ("uHigh", a.high);
        pStep->setUniform ("uRise", a.rise);
        for (int s = 0; s < iters; ++s)
        {
            gl.bindTex (*pStep, "uC", 0, chem.r().tex);
            gl.bindTarget (chem.w());
            gl.drawQuad();
            chem.swap();
        }
    }

    void draw (VizGL& gl, int w, int h) override
    {
        pBloom->use();
        gl.bindTex (*pBloom, "uC", 0, chem.r().tex);
        pBloom->setUniform ("uTx", 1.0f / (float) GW, 1.0f / (float) GH);
        pBloom->setUniform ("uHit", gl.audio.hitEnv);
        gl.setFrameUniforms (*pBloom, BW, BH);
        gl.bindTarget (bloomA); gl.drawQuad();

        gl.blurBloom (bloomA, bloomB, 1.65f);

        gl.bindScreen (w, h);
        const auto& a = gl.audio;
        pShow->use();
        gl.bindTex (*pShow, "uC", 0, chem.r().tex);
        gl.bindTex (*pShow, "uB", 1, bloomA.tex);
        gl.bindTex (*pShow, "uAudio", 2, gl.audioTex);
        pShow->setUniform ("uTx", 1.0f / (float) GW, 1.0f / (float) GH);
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
    void splatSeed (VizGL& gl, float x, float y, float radius, float amp)
    {
        pSeed->use();
        gl.bindTex (*pSeed, "uC", 0, chem.r().tex);
        pSeed->setUniform ("uPt", x, y);
        pSeed->setUniform ("uR", radius);
        pSeed->setUniform ("uAmp", amp);
        pSeed->setUniform ("uAsp", gl.aspect);
        gl.bindTarget (chem.w()); gl.drawQuad(); chem.swap();
    }

    std::vector<float> seedChemicals (VizGL& gl)
    {
        std::vector<float> d ((size_t) (GW * GH * 4));
        for (int y = 0; y < GH; ++y)
            for (int x = 0; x < GW; ++x)
            {
                const size_t idx = (size_t) (y * GW + x) * 4;
                d[idx + 0] = 1.0f;
                d[idx + 1] = 0.0f;
                d[idx + 2] = 0.0f;
                d[idx + 3] = 0.0f;
            }
        auto dropSeed = [&] (float cx, float cy, float rad)
        {
            const int rx = juce::jmax (2, (int) (rad * (float) GW));
            const int ry = juce::jmax (2, (int) (rad * (float) GH));
            const int x0 = (int) (cx * (float) GW), y0 = (int) (cy * (float) GH);
            for (int dy = -ry; dy <= ry; ++dy)
                for (int dx = -rx; dx <= rx; ++dx)
                {
                    if (dx * dx / (float) (rx * rx) + dy * dy / (float) (ry * ry) > 1.0f) continue;
                    const int px = (x0 + dx + GW) % GW;
                    const int py = (y0 + dy + GH) % GH;
                    const size_t idx = (size_t) (py * GW + px) * 4;
                    d[idx + 0] = 0.50f;
                    d[idx + 1] = 0.25f + 0.12f * gl.rng.nextFloat();
                    d[idx + 2] = 0.5f;
                }
        };
        dropSeed (0.5f, 0.5f, 0.045f);
        for (int i = 0; i < 16; ++i)
        {
            const float ang = (float) i / 16.0f * 6.28318f;
            dropSeed (0.5f + std::cos (ang) * 0.20f / gl.aspect, 0.5f + std::sin (ang) * 0.20f, 0.022f);
        }
        return d;
    }

    int GW = 768, GH = 432, BW = 384, BH = 216, regime = 0;
    float curF = 0.0545f, curK = 0.0620f, targetF = 0.0545f, targetK = 0.0620f, t = 0.0f;
    bool needBurst = false;
    VizPair chem;
    VizTarget bloomA, bloomB;
    std::unique_ptr<juce::OpenGLShaderProgram> pSeed, pStep, pBloom, pShow;
};
