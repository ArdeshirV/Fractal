import QtQuick
import QtQuick.Controls
import Fractals

ApplicationWindow {
    visible: true
    visibility: Window.FullScreen
    title: "Fractal Explorer"
    color: "black"

    Shortcut {
        sequence: "Esc"
        onActivated: Qt.quit()
    }
    Shortcut {
        sequence: "F11"
        onActivated: visibility = (visibility === Window.FullScreen) ? Window.Windowed : Window.FullScreen
    }
    FractalView {
        id: fv
        anchors.fill: parent
        type: typeBox.currentIndex
        maxIter: Math.round(iterSlider.value)
        palette: palBox.currentIndex

        DragHandler {                      // pan with mouse or one finger
            target: null
            maximumPointCount: 1
            property real px: 0
            property real py: 0
            onActiveChanged: if (active) { px = 0; py = 0 }
            onTranslationChanged: {
                fv.panBy(translation.x - px, translation.y - py)
                px = translation.x; py = translation.y
            }
        }
        PinchHandler {                     // pinch to zoom on touch screens
            target: null
            property real last: 1
            onActiveChanged: if (active) last = 1
            onActiveScaleChanged: {
                fv.zoomAt(centroid.position.x, centroid.position.y, activeScale / last)
                last = activeScale
            }
        }
        TapHandler {                       // left double click zooms in
            onDoubleTapped: (p) => fv.zoomAt(p.position.x, p.position.y, 2.5)
        }
        TapHandler {                       // right double click zooms out
            onDoubleTapped: (p) => fv.zoomAt(p.position.x, p.position.y, 0.4)
            acceptedButtons: Qt.RightButton
        }
        MouseArea {                       // mouse wheel zooms in/out
            anchors.fill: parent
            onWheel: (e) => fv.zoomAt(e.x, e.y, Math.pow(1.0015, e.angleDelta.y))
        }
    }

    Rectangle {
        anchors { left: parent.left; right: parent.right; top: parent.top }
        height: flow.implicitHeight + 16
        color: "#cc0d1017"
        Flow {
            id: flow
            x: 8; y: 8
            width: parent.width - 16
            spacing: 8
            ComboBox {
                id: typeBox
                model: ["Mandelbrot", "Julia", "Burning Ship", "Tricorn", "Multibrot (z³)", "Newton (z³−1)"]
            }
            ComboBox { id: palBox; model: ["Classic", "Rainbow", "Fire", "Mono"] }
            Slider { id: iterSlider; width: 160; from: 50; to: 1000; value: 200; stepSize: 10 }
            Button { text: "Julia c"; visible: typeBox.currentIndex === 1; onClicked: fv.nextJulia() }
            Button { text: "Reset"; onClicked: fv.reset() }
        }
    }

    Label {
        anchors { left: parent.left; bottom: parent.bottom }
        padding: 6
        text: fv.info
        color: "white"
        background: Rectangle { color: "#99000000" }
    }
    BusyIndicator {
        anchors { right: parent.right; bottom: parent.bottom }
        running: fv.busy
        width: 32; height: 32
    }
}
