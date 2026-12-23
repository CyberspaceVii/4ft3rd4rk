// Swarm motion shared by the KDE and GNOME versions.

export const MAX_TOASTERS = 50;
export const MOUTH_A = 118;
export const MOUTH_B = 16;
export const CAPTURE = 1.45;
export const END = 0.1;
export const FLIGHT_ANGLE = 39;
export const ZAP_DELAY = 0.25;
export const ZAP_LIFE = 0.52;
export const MAX_ZAPS = 32;

// Each PNG has a glow margin around the width x height sprite box.
export const BUDDY = {width: 480, height: 321, margin: 96};
export const TUB = {width: 1040, height: 650, margin: 42};

const DEG = Math.PI / 180;
const clamp = (v, lo, hi) => Math.max(lo, Math.min(hi, v));

export function sceneScale(width, height) {
    return Math.min(1, width / 800, height / 600);
}

export function resizeSwarm(s, width, height) {
    s.width = width;
    s.height = height;
    const tubWidth = Math.min(0.5 * Math.min(width, height), 520);
    s.cx = width * 0.97 - tubWidth / 2;
    s.cy = height * 0.97 - tubWidth * 100 / 160 / 2;
    s.k = tubWidth / 320;
    s.diagonal = Math.hypot(width, height);
}

function toasterRect(t) {
    return {
        x: t.x + t.width * (1 - t.scale) / 2,
        y: t.y + t.height * (1 - t.scale) / 2,
        w: t.width * t.scale,
        h: t.height * t.scale,
    };
}

function clearSpawn(s, t, x, y) {
    for (const other of s.toasters) {
        if (other === t || other.mode === 'wait')
            continue;
        const r = toasterRect(other);
        if (x < r.x + r.w + 14 && r.x < x + t.width + 14 &&
            y < r.y + r.h + 14 && r.y < y + t.height + 14)
            return false;
    }
    return true;
}

function launch(s, t, x, y) {
    const speed = s.diagonal / (13 + 9 * s.random());
    t.x = x;
    t.y = y;
    t.vx = speed * Math.cos(FLIGHT_ANGLE * DEG);
    t.vy = speed * Math.sin(FLIGHT_ANGLE * DEG);
    t.mode = 'fly';
    t.scale = t.alpha = 1;
    t.rotation = t.age = 0;
    t.behind = false;
}

function respawn(s, t) {
    for (let attempt = 0; attempt < 18; attempt++) {
        const left = s.random() < 0.5;
        const x = left ? -t.width - 12 - 80 * s.random()
            : s.random() * s.width * 0.62 - t.width / 2;
        const y = left ? s.random() * s.height * 0.7 - t.height / 2
            : -t.height - 12 - 80 * s.random();
        if (clearSpawn(s, t, x, y)) {
            launch(s, t, x, y);
            return;
        }
    }
    t.mode = 'wait';
    t.waitUntil = s.elapsed + 0.25;
}

export function createSwarm(width, height, count, random = Math.random) {
    const s = {random, count: clamp(Math.round(count), 1, MAX_TOASTERS),
        elapsed: 0, zapSequence: 0, toasters: [], zaps: []};
    resizeSwarm(s, width, height);
    for (let i = 0; i < s.count; i++) {
        const t = {x: 0, y: 0, vx: 0, vy: 0, scale: 0, alpha: 0, rotation: 0,
            waitUntil: 0, age: 0, theta: 0, u: 0, direction: 1, blend: 0,
            fromX: 0, fromY: 0, behind: false, mode: 'wait'};
        t.width = Math.round(120 * (0.5 + 0.55 * random()) + 60);
        t.height = Math.round(t.width * 0.66875);
        s.toasters.push(t);
        for (let attempt = 0; attempt < 60; attempt++) {
            const x = -0.08 * width + 0.75 * random() * width;
            const y = -0.05 * height + 0.75 * random() * height;
            const distance = Math.hypot(x + t.width / 2 - s.cx, y + t.height / 2 - s.cy);
            if (distance >= CAPTURE * MOUTH_A * s.k * 1.7 + t.width && clearSpawn(s, t, x, y)) {
                launch(s, t, x, y);
                break;
            }
        }
        if (t.mode === 'wait')
            t.waitUntil = 3 * random();
    }
    return s;
}

function capture(s, t) {
    const x = (t.x + t.width / 2 - s.cx) / s.k;
    const y = (t.y + t.height / 2 - s.cy) / s.k;
    t.mode = 'captured';
    t.theta = Math.atan2(y / MOUTH_B, x / MOUTH_A);
    t.u = CAPTURE;
    t.direction = x * t.vy - y * t.vx >= 0 ? 1 : -1;
    t.blend = 0;
    t.fromX = t.x;
    t.fromY = t.y;
}

function addZap(s, t) {
    if (s.zaps.length >= MAX_ZAPS)
        return;
    s.zapSequence = (s.zapSequence + 1) >>> 0;
    s.zaps.push({x: t.x + t.width / 2, y: t.y + t.height / 2,
        start: s.elapsed + ZAP_DELAY, seed: Math.imul(7919, s.zapSequence) >>> 0});
}

export function stepSwarm(s, dt) {
    s.elapsed += dt;
    const speed = s.diagonal / 17;
    const gravity = (0.95 * speed) ** 2 * s.diagonal * 0.3;
    const softening = (MOUTH_A * s.k * 0.6) ** 2;
    const captureRadius = CAPTURE * MOUTH_A * s.k;
    s.zaps = s.zaps.filter(z => s.elapsed < z.start + ZAP_LIFE);
    for (const t of s.toasters) {
        if (t.mode === 'wait') {
            if (s.elapsed >= t.waitUntil)
                respawn(s, t);
            continue;
        }
        t.age += dt;
        if (t.mode === 'fly') {
            const dx = s.cx - t.x - t.width / 2;
            const dy = s.cy - t.y - t.height / 2;
            const distance = Math.hypot(dx, dy);
            if (distance > 0) {
                const acceleration = gravity / (distance * distance + softening);
                t.vx += acceleration * dx / distance * dt;
                t.vy += acceleration * dy / distance * dt;
            }
            t.x += t.vx * dt;
            t.y += t.vy * dt;
            const angle = Math.atan2(t.vy, t.vx) / DEG - FLIGHT_ANGLE;
            t.rotation += (clamp(angle, -35, 35) - t.rotation) * Math.min(1, 4 * dt);
            if (distance < captureRadius)
                capture(s, t);
            else if (t.age > 1 && (t.x > s.width + 60 || t.y > s.height + 60 ||
                     t.x + t.width < -500 || t.y + t.height < -500))
                respawn(s, t);
            continue;
        }
        t.u = Math.max(END, t.u - 0.36 * t.u * dt);
        t.theta += 1.15 * t.direction * t.u ** -1.5 * dt;
        const x = s.cx + MOUTH_A * t.u * Math.cos(t.theta) * s.k - t.width / 2;
        const y = s.cy + MOUTH_B * t.u * Math.sin(t.theta) * s.k - t.height / 2;
        t.blend = Math.min(1, t.blend + dt / 0.8);
        const blend = t.blend * t.blend * (3 - 2 * t.blend);
        t.x = t.fromX + (x - t.fromX) * blend;
        t.y = t.fromY + (y - t.fromY) * blend;
        t.rotation *= 1 - Math.min(1, 2 * dt);
        const progress = Math.max(0, (t.u - END) / (CAPTURE - END));
        t.behind = progress < 0.7;
        t.scale = progress ** 0.75 * (0.85 + 0.15 * Math.sin(t.theta));
        t.alpha = Math.min(1, 4 * progress);
        if (progress <= 0.015) {
            t.mode = 'wait';
            t.alpha = t.scale = 0;
            t.waitUntil = s.elapsed + 0.6 + 2 * s.random();
            addZap(s, t);
        }
    }
}

// Wing flap: horizontal and vertical squash on a 450 ms beat.
export function flap(elapsed) {
    const f = (1 - Math.cos(elapsed * Math.PI / 0.45)) / 2;
    return {x: 1 + 0.03 * f, y: 1 - 0.1 * f};
}

export function toasterVisible(t) {
    return t.mode !== 'wait' && t.scale > 0;
}

export function zapFrame(s, zap) {
    const t = (s.elapsed - zap.start) / ZAP_LIFE;
    if (t < 0 || t >= 1)
        return null;
    const p = t < 0.25 ? t / 0.25 : (t - 0.25) / 0.75;
    const ease = 1 - (1 - p) ** 3;
    return {
        scale: (t < 0.25 ? 0.4 + 0.6 * ease : 1 + 0.35 * ease) * s.k * 0.9,
        alpha: 0.85 * (t < 0.25 ? ease : 1 - ease),
    };
}

// Six jagged bolts around a 22x9 ring, in zap units (see zapFrame().scale).
export const ZAP_RADIUS = 44;
export function zapBolts(seed) {
    let state = seed >>> 0;
    const next = () => {
        state = state * 16807 % 2147483647;
        return state / 2147483647;
    };
    const bolts = [];
    for (let i = 0; i < 6; i++) {
        const angle = i / 6 * 2 * Math.PI + 0.6 * next();
        const points = [[8 * Math.cos(angle), 8 * Math.sin(angle) * 0.6]];
        for (let r = 16; r <= 40; r += 12) {
            const wiggle = angle + 0.7 * (next() - 0.5);
            points.push([r * Math.cos(wiggle), r * Math.sin(wiggle) * 0.6]);
        }
        bolts.push(points);
    }
    return bolts;
}

// Halo, glow and core: [extra line width, alpha factor].
export const ZAP_STROKES = [[5, 0.15], [2, 0.32], [0, 1]];
export const ZAP_COLOR = [0.22, 0.78, 1];
export const BACKGROUND = [5 / 255, 5 / 255, 10 / 255];
