import QtQuick

Canvas {
	 id: canvasGrid
	 objectName: "canvasGrid"
	 required property bool tiledViewport
	 required property bool darkTheme
	 required property var diagram
	 required property var canvasViewport
	 required property var canvasScene

	 property real viewOriginX: tiledViewport
		? Math.max(0, (canvasViewport.contentX - canvasScene.x) / Math.max(0.01, diagram.scaleFactor))
		: 0
	 property real viewOriginY: tiledViewport
		? Math.max(0, (canvasViewport.contentY - canvasScene.y) / Math.max(0.01, diagram.scaleFactor))
		: 0
	 property bool profileStressPaint: false
	 property real stressPaintDurationMs: 0
	 property int stressDotCount: 0

	 x: tiledViewport ? viewOriginX : 0
	 y: tiledViewport ? viewOriginY : 0
	 width: tiledViewport ? Math.max(1, canvasViewport.width) : canvasScene.width
	 height: tiledViewport ? Math.max(1, canvasViewport.height) : canvasScene.height
	 scale: tiledViewport ? 1 / Math.max(0.01, diagram.scaleFactor) : 1
	 transformOrigin: Item.TopLeft

	 onPaint: {
		var stressPaintStart = profileStressPaint ? Date.now() : 0;
		var renderedDotCount = 0;
		var ctx = getContext("2d");
		ctx.reset();

		var scaleFactor = Math.max(0.01, diagram.scaleFactor);
		if (tiledViewport)
			ctx.scale(scaleFactor, scaleFactor);

		// Render a single, evenly spaced dot grid. Dashed horizontal and
		// vertical strokes alias into a second-looking square lattice when
		// zoomed out, especially on the large-network tiled canvas.
		var gridStep = 10 * Math.max(1, Math.ceil(14 / (10 * scaleFactor)));
		var dotSize = 1 / scaleFactor;
		ctx.fillStyle = darkTheme ? "#273442" : "#dedcd5";

		var firstX = Math.ceil((viewOriginX + 0.001) / gridStep) * gridStep;
		var firstY = Math.ceil((viewOriginY + 0.001) / gridStep) * gridStep;
		var tileWidth = tiledViewport ? canvasViewport.width / scaleFactor : width;
		var tileHeight = tiledViewport ? canvasViewport.height / scaleFactor : height;

		for (var gridX = firstX; gridX < viewOriginX + tileWidth; gridX += gridStep) {
			for (var gridY = firstY; gridY < viewOriginY + tileHeight; gridY += gridStep) {
				ctx.fillRect(gridX - viewOriginX - dotSize / 2,
					gridY - viewOriginY - dotSize / 2, dotSize, dotSize);
				if (stressPaintStart)
					renderedDotCount++;
			}
		}
		if (stressPaintStart) {
			stressDotCount = renderedDotCount;
			stressPaintDurationMs = Date.now() - stressPaintStart;
		}
	}

	 onWidthChanged: requestPaint()
	 onHeightChanged: requestPaint()
	 onXChanged: requestPaint()
	 onYChanged: requestPaint()
}
