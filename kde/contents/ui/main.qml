import QtQuick
import org.kde.plasma.plasmoid

WallpaperItem {
    id: root

    Scene {
        anchors.fill: parent
        count: root.configuration.Count
        speed: root.configuration.Speed
    }
}
