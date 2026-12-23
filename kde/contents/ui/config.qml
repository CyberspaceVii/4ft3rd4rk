import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Kirigami.FormLayout {
    id: root

    property alias cfg_Count: countBox.value
    property real cfg_Speed: 1.0

    QQC2.SpinBox {
        id: countBox
        Kirigami.FormData.label: i18n("Toasters:")
        from: 1
        to: 50
    }

    RowLayout {
        Kirigami.FormData.label: i18n("Speed:")
        QQC2.Slider {
            id: speedSlider
            from: 0.1
            to: 3
            stepSize: 0.1
            value: root.cfg_Speed
            onMoved: root.cfg_Speed = Math.round(value * 10) / 10
        }
        QQC2.Label {
            text: i18n("%1×", root.cfg_Speed.toFixed(1))
        }
    }
}
