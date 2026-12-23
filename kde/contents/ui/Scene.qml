import QtQuick
import "swarm.mjs" as Core

Item {
    id: scene

    property int count: 7
    property real speed: 1.0
    property bool running: visible && width > 0 && height > 0
    property url imageDir: Qt.resolvedUrl("../images/")

    property var swarm: null
    readonly property real sceneScale: Core.sceneScale(width, height)

    clip: true

    function rebuild() {
        if (width <= 0 || height <= 0)
            return;
        swarm = Core.createSwarm(Math.round(width / sceneScale),
                                 Math.round(height / sceneScale), count);
        toasters.model = swarm.toasters.length;
        layoutTub();
        place();
    }

    function layoutTub() {
        const k = swarm.k;
        const w = (Core.TUB.width + 2 * Core.TUB.margin) * 320 * k / Core.TUB.width;
        const h = (Core.TUB.height + 2 * Core.TUB.margin) * 200 * k / Core.TUB.height;
        for (const tub of [tubBack, tubFront]) {
            tub.width = w;
            tub.height = h;
            tub.x = swarm.cx - w / 2;
            tub.y = swarm.cy - h / 2;
        }
    }

    function advance(dt) {
        if (!swarm)
            return;
        Core.stepSwarm(swarm, Math.max(0, Math.min(dt, 0.05)) * speed);
        place();
    }

    function place() {
        const f = Core.flap(swarm.elapsed);
        for (let i = 0; i < swarm.toasters.length; i++) {
            const t = swarm.toasters[i];
            const sprite = toasters.itemAt(i);
            if (!sprite)
                continue;
            sprite.visible = Core.toasterVisible(t);
            if (!sprite.visible)
                continue;
            const w = t.width * (Core.BUDDY.width + 2 * Core.BUDDY.margin) / Core.BUDDY.width;
            const h = t.height * (Core.BUDDY.height + 2 * Core.BUDDY.margin) / Core.BUDDY.height;
            sprite.width = w;
            sprite.height = h;
            sprite.x = t.x + t.width / 2 - w / 2;
            sprite.y = t.y + t.height / 2 - h / 2;
            sprite.sx = t.scale * f.x;
            sprite.sy = t.scale * f.y;
            sprite.spin = t.rotation;
            sprite.opacity = t.alpha;
            sprite.z = t.behind ? 1 : 3;
        }
        for (let i = 0; i < zaps.count; i++) {
            const slot = zaps.itemAt(i);
            const zap = i < swarm.zaps.length ? swarm.zaps[i] : null;
            const frame = zap ? Core.zapFrame(swarm, zap) : null;
            slot.visible = frame !== null;
            if (!frame)
                continue;
            slot.zap = zap;
            slot.frame = frame;
            slot.x = zap.x - slot.width / 2;
            slot.y = zap.y - slot.height / 2;
            slot.requestPaint();
        }
    }

    onWidthChanged: Qt.callLater(rebuild)
    onHeightChanged: Qt.callLater(rebuild)
    onCountChanged: Qt.callLater(rebuild)
    Component.onCompleted: rebuild()

    Rectangle {
        anchors.fill: parent
        color: Qt.rgba(Core.BACKGROUND[0], Core.BACKGROUND[1], Core.BACKGROUND[2], 1)
    }

    Item {
        id: stage
        width: scene.width / scene.sceneScale
        height: scene.height / scene.sceneScale
        scale: scene.sceneScale
        transformOrigin: Item.TopLeft

        Image {
            id: tubBack
            z: 0
            source: scene.imageDir + "tub-back.png"
            smooth: true
            mipmap: true
        }

        Repeater {
            id: toasters
            model: 0
            delegate: Image {
                property real sx: 1
                property real sy: 1
                property real spin: 0
                visible: false
                source: scene.imageDir + "buddy.png"
                smooth: true
                mipmap: true
                transform: [
                    Scale { origin.x: width / 2; origin.y: height / 2; xScale: sx; yScale: sy },
                    Rotation { origin.x: width / 2; origin.y: height / 2; angle: spin }
                ]
            }
        }

        Image {
            id: tubFront
            z: 2
            source: scene.imageDir + "tub-front.png"
            smooth: true
            mipmap: true
        }

        Repeater {
            id: zaps
            model: Core.MAX_ZAPS
            delegate: Canvas {
                property var zap: null
                property var frame: null
                readonly property real reach: (Core.ZAP_RADIUS + 4) * 1.35 * 0.9 *
                                              (scene.swarm ? scene.swarm.k : 1)
                z: 4
                visible: false
                width: 2 * reach
                height: 2 * reach
                onPaint: {
                    const ctx = getContext("2d");
                    ctx.reset();
                    if (!zap || !frame)
                        return;
                    const c = Core.ZAP_COLOR;
                    const stroke = (lineWidth, alpha) => {
                        for (const [extra, factor] of Core.ZAP_STROKES) {
                            ctx.strokeStyle = Qt.rgba(c[0], c[1], c[2], alpha * factor);
                            ctx.lineWidth = lineWidth + extra;
                            ctx.stroke();
                        }
                    };
                    ctx.translate(width / 2, height / 2);
                    ctx.scale(frame.scale, frame.scale);
                    ctx.lineJoin = "round";
                    ctx.lineCap = "round";
                    ctx.beginPath();
                    ctx.save();
                    ctx.scale(22, 9);
                    ctx.arc(0, 0, 1, 0, 2 * Math.PI, false);
                    ctx.restore();
                    stroke(2, frame.alpha * 0.7);
                    ctx.beginPath();
                    for (const bolt of Core.zapBolts(zap.seed)) {
                        ctx.moveTo(bolt[0][0], bolt[0][1]);
                        for (let p = 1; p < bolt.length; p++)
                            ctx.lineTo(bolt[p][0], bolt[p][1]);
                    }
                    stroke(1.6, frame.alpha * 0.85);
                }
            }
        }
    }

    FrameAnimation {
        running: scene.running && scene.swarm !== null
        onTriggered: scene.advance(frameTime)
    }
}
