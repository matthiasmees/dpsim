import QtQuick

DragHandler {
	required property var viewport
	property real panStartContentX: 0
	property real panStartContentY: 0
	property real panStartTranslationX: 0
	property real panStartTranslationY: 0
	signal panStarted

	target: null
	acceptedButtons: Qt.MiddleButton

	onActiveChanged: {
		if (!active) return
		panStartContentX = viewport.contentX
		panStartContentY = viewport.contentY
		panStartTranslationX = translation.x
		panStartTranslationY = translation.y
		panStarted()
	}

	onTranslationChanged: {
		if (!active) return
		viewport.contentX = Math.max(0, Math.min(
			viewport.contentWidth - viewport.width,
			panStartContentX - (translation.x - panStartTranslationX)))
		viewport.contentY = Math.max(0, Math.min(
			viewport.contentHeight - viewport.height,
			panStartContentY - (translation.y - panStartTranslationY)))
	}
}
