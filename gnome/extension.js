// Idle screensaver overlay. It never locks: GNOME's own blank and lock timers
// keep running, and the extension is disabled whenever the screen locks.

import Cairo from 'cairo';
import Clutter from 'gi://Clutter';
import Gio from 'gi://Gio';
import GLib from 'gi://GLib';
import Graphene from 'gi://Graphene';
import Meta from 'gi://Meta';
import Shell from 'gi://Shell';
import St from 'gi://St';

import * as Main from 'resource:///org/gnome/shell/ui/main.js';
import {Extension} from 'resource:///org/gnome/shell/extensions/extension.js';

import * as Core from './swarm.js';

const GSM_INHIBIT_IDLE = 8;
const MOTION_SLOP = 8;
const FADE_MS = 600;

function imageActor(file, paddedWidth) {
    // St.Icon fits the image into a square and centres it, which is exactly
    // the sprite box we want; size it by the padded width.
    return new St.Icon({
        gicon: new Gio.FileIcon({file}),
        icon_size: Math.max(1, Math.round(paddedWidth)),
        pivot_point: new Graphene.Point({x: 0.5, y: 0.5}),
    });
}

function centre(actor, cx, cy, size) {
    actor.set_position(Math.round(cx - size / 2), Math.round(cy - size / 2));
}

class Scene {
    constructor(parent, monitor, dir, count) {
        this.actor = new St.Widget({
            x: monitor.x, y: monitor.y, width: monitor.width, height: monitor.height,
            style: 'background-color: #05050a;',
            clip_to_allocation: true,
        });
        parent.add_child(this.actor);

        const scale = Core.sceneScale(monitor.width, monitor.height);
        this.swarm = Core.createSwarm(Math.round(monitor.width / scale),
            Math.round(monitor.height / scale), count);
        this.stage = new Clutter.Actor({scale_x: scale, scale_y: scale});
        this.actor.add_child(this.stage);

        const s = this.swarm;
        const tubSize = (Core.TUB.width + 2 * Core.TUB.margin) * 320 * s.k / Core.TUB.width;
        this.tubBack = imageActor(dir.get_child('tub-back.png'), tubSize);
        this.tubFront = imageActor(dir.get_child('tub-front.png'), tubSize);
        centre(this.tubBack, s.cx, s.cy, tubSize);
        centre(this.tubFront, s.cx, s.cy, tubSize);
        this.stage.add_child(this.tubBack);
        this.stage.add_child(this.tubFront);

        const buddy = dir.get_child('buddy.png');
        this.sprites = s.toasters.map(t => {
            const size = t.width * (Core.BUDDY.width + 2 * Core.BUDDY.margin) / Core.BUDDY.width;
            const sprite = imageActor(buddy, size);
            sprite.visible = false;
            sprite._size = size;
            sprite._behind = false;
            this.stage.insert_child_above(sprite, this.tubFront);
            return sprite;
        });

        this.zapReach = (Core.ZAP_RADIUS + 4) * 1.35 * 0.9 * s.k;
        this.zapAreas = [];
        this.place();
    }

    _zapArea() {
        const side = Math.ceil(2 * this.zapReach);
        const area = new St.DrawingArea({width: side, height: side});
        area.connect('repaint', () => this._paintZap(area));
        this.stage.add_child(area);
        return area;
    }

    _paintZap(area) {
        const cr = area.get_context();
        const [width, height] = area.get_surface_size();
        cr.save();
        cr.setOperator(Cairo.Operator.CLEAR);
        cr.paint();
        cr.restore();
        const zap = area._zap, frame = area._frame;
        if (zap && frame) {
            const c = Core.ZAP_COLOR;
            const stroke = (lineWidth, alpha) => {
                for (const [extra, factor] of Core.ZAP_STROKES) {
                    cr.setSourceRGBA(c[0], c[1], c[2], alpha * factor);
                    cr.setLineWidth(lineWidth + extra);
                    cr.strokePreserve();
                }
                cr.newPath();
            };
            cr.translate(width / 2, height / 2);
            // The surface is in device pixels; scale scene units to match.
            cr.scale(frame.scale * width / area.width, frame.scale * height / area.height);
            cr.setLineJoin(Cairo.LineJoin.ROUND);
            cr.setLineCap(Cairo.LineCap.ROUND);
            cr.save();
            cr.scale(22, 9);
            cr.arc(0, 0, 1, 0, 2 * Math.PI);
            cr.restore();
            stroke(2, frame.alpha * 0.7);
            for (const bolt of Core.zapBolts(zap.seed)) {
                cr.moveTo(bolt[0][0], bolt[0][1]);
                for (let p = 1; p < bolt.length; p++)
                    cr.lineTo(bolt[p][0], bolt[p][1]);
            }
            stroke(1.6, frame.alpha * 0.85);
        }
        cr.$dispose();
    }

    step(dt) {
        Core.stepSwarm(this.swarm, dt);
        this.place();
    }

    place() {
        const s = this.swarm;
        const f = Core.flap(s.elapsed);
        s.toasters.forEach((t, i) => {
            const sprite = this.sprites[i];
            sprite.visible = Core.toasterVisible(t);
            if (!sprite.visible)
                return;
            centre(sprite, t.x + t.width / 2, t.y + t.height / 2, sprite._size);
            sprite.scale_x = t.scale * f.x;
            sprite.scale_y = t.scale * f.y;
            sprite.rotation_angle_z = t.rotation;
            sprite.opacity = Math.round(255 * t.alpha);
            if (sprite._behind !== t.behind) {
                sprite._behind = t.behind;
                if (t.behind)
                    this.stage.set_child_below_sibling(sprite, this.tubFront);
                else
                    this.stage.set_child_above_sibling(sprite, this.tubFront);
            }
        });
        while (this.zapAreas.length < s.zaps.length)
            this.zapAreas.push(this._zapArea());
        this.zapAreas.forEach((area, i) => {
            const zap = s.zaps[i];
            const frame = zap ? Core.zapFrame(s, zap) : null;
            area.visible = frame !== null;
            if (!frame)
                return;
            area._zap = zap;
            area._frame = frame;
            centre(area, zap.x, zap.y, area.width);
            this.stage.set_child_above_sibling(area, null);
            area.queue_repaint();
        });
    }

    destroy() {
        this.actor.destroy();
    }
}

export default class FourAfterDark extends Extension {
    enable() {
        this._settings = this.getSettings();
        this._images = this.dir.get_child('images');
        this._idleMonitor = global.backend.get_core_idle_monitor();
        this._settingsIds = [
            this._settings.connect('changed::delay', () => this._armIdle()),
            this._settings.connect('changed::preview', () => this._preview()),
        ];
        this._monitorsId = Main.layoutManager.connect('monitors-changed', () => this._hide());
        this._armIdle();
    }

    disable() {
        this._hide();
        if (this._previewId)
            GLib.source_remove(this._previewId);
        this._previewId = 0;
        if (this._idleWatch)
            this._idleMonitor.remove_watch(this._idleWatch);
        this._idleWatch = 0;
        this._settingsIds.forEach(id => this._settings.disconnect(id));
        Main.layoutManager.disconnect(this._monitorsId);
        this._settings = this._idleMonitor = this._images = null;
    }

    _armIdle() {
        if (this._idleWatch)
            this._idleMonitor.remove_watch(this._idleWatch);
        const ms = Math.max(1, this._settings.get_int('delay')) * 60 * 1000;
        this._idleWatch = this._idleMonitor.add_idle_watch(ms, () => this._onIdle());
    }

    _onIdle() {
        if (this._root || Main.sessionMode.isLocked)
            return;
        Gio.DBus.session.call('org.gnome.SessionManager', '/org/gnome/SessionManager',
            'org.gnome.SessionManager', 'IsInhibited', new GLib.Variant('(u)', [GSM_INHIBIT_IDLE]),
            new GLib.VariantType('(b)'), Gio.DBusCallFlags.NONE, -1, null, (bus, result) => {
                let inhibited = false;
                try {
                    [inhibited] = bus.call_finish(result).deepUnpack();
                } catch (e) {
                    // No session manager: treat as not inhibited.
                }
                if (!inhibited && this._settings)
                    this._show(0);
            });
    }

    _preview() {
        // Give the user a moment to let go of the mouse.
        if (this._previewId)
            GLib.source_remove(this._previewId);
        this._previewId = GLib.timeout_add(GLib.PRIORITY_DEFAULT, 1000, () => {
            this._previewId = 0;
            this._show(750);
            return GLib.SOURCE_REMOVE;
        });
    }

    _show(graceMs) {
        if (this._root || Main.sessionMode.isLocked)
            return;
        const root = new St.Widget({
            reactive: true, can_focus: true, opacity: 0,
            x: 0, y: 0, width: global.stage.width, height: global.stage.height,
        });
        Main.layoutManager.uiGroup.add_child(root);
        Main.layoutManager.uiGroup.set_child_above_sibling(root, null);

        const grab = Main.pushModal(root, {actionMode: Shell.ActionMode.NONE});
        // GNOME 45-50 can refuse a grab (another client holds one); 51 always grants it.
        if (grab.get_seat_state && !(grab.get_seat_state() & Clutter.GrabState.KEYBOARD)) {
            Main.popModal(grab);
            root.destroy();
            return;
        }
        this._root = root;
        this._grab = grab;

        const count = this._settings.get_int('count');
        this._scenes = Main.layoutManager.monitors.map(m => new Scene(root, m, this._images, count));
        this._speed = this._settings.get_double('speed');
        this._armedAt = GLib.get_monotonic_time() + graceMs * 1000;
        [this._pointerX, this._pointerY] = global.get_pointer();

        this._cursorTracker = global.backend.get_cursor_tracker?.() ??
            Meta.CursorTracker.get_for_display(global.display);
        if (this._cursorTracker.inhibit_cursor_visibility)
            this._cursorTracker.inhibit_cursor_visibility();
        else
            this._cursorTracker.set_pointer_visible(false);

        root.connect('captured-event', (actor, event) => this._onEvent(event));
        this._activeWatch = 0;
        this._armTimeoutId = GLib.timeout_add(GLib.PRIORITY_DEFAULT, Math.max(1, graceMs), () => {
            this._armTimeoutId = 0;
            // Catches input that reaches GNOME's own shield first.
            this._activeWatch = this._idleMonitor.add_user_active_watch(() => {
                this._activeWatch = 0;
                this._hide();
            });
            return GLib.SOURCE_REMOVE;
        });

        this._last = GLib.get_monotonic_time();
        this._timeline = new Clutter.Timeline({actor: root, duration: 1000, repeat_count: -1});
        this._timeline.connect('new-frame', () => {
            const now = GLib.get_monotonic_time();
            const dt = Math.max(0, Math.min((now - this._last) / 1e6, 0.05)) * this._speed;
            this._last = now;
            this._scenes.forEach(scene => scene.step(dt));
        });
        this._timeline.start();
        root.ease({opacity: 255, duration: FADE_MS, mode: Clutter.AnimationMode.EASE_OUT_QUAD});
    }

    _onEvent(event) {
        if (GLib.get_monotonic_time() < this._armedAt)
            return Clutter.EVENT_STOP;
        switch (event.type()) {
        case Clutter.EventType.KEY_PRESS:
        case Clutter.EventType.BUTTON_PRESS:
        case Clutter.EventType.TOUCH_BEGIN:
        case Clutter.EventType.SCROLL:
            this._hide();
            break;
        case Clutter.EventType.MOTION: {
            const [x, y] = event.get_coords();
            if (Math.hypot(x - this._pointerX, y - this._pointerY) > MOTION_SLOP)
                this._hide();
            break;
        }
        }
        return Clutter.EVENT_STOP;
    }

    _hide() {
        if (!this._root)
            return;
        if (this._armTimeoutId)
            GLib.source_remove(this._armTimeoutId);
        this._armTimeoutId = 0;
        if (this._activeWatch)
            this._idleMonitor.remove_watch(this._activeWatch);
        this._activeWatch = 0;
        this._timeline.stop();
        this._timeline = null;
        if (this._cursorTracker.uninhibit_cursor_visibility)
            this._cursorTracker.uninhibit_cursor_visibility();
        else
            this._cursorTracker.set_pointer_visible(true);
        this._cursorTracker = null;
        Main.popModal(this._grab);
        this._grab = null;
        this._scenes.forEach(scene => scene.destroy());
        this._scenes = null;
        this._root.destroy();
        this._root = null;
    }
}
