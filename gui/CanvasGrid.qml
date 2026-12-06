import QtQuick

Canvas {
	 id: canvasGrid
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

	 x: tiledViewport ? viewOriginX : 0
	 y: tiledViewport ? viewOriginY : 0
	 width: tiledViewport ? Math.max(1, canvasViewport.width) : canvasScene.width
	 height: tiledViewport ? Math.max(1, canvasViewport.height) : canvasScene.height
	 scale: tiledViewport ? 1 / Math.max(0.01, diagram.scaleFactor) : 1
	 transformOrigin: Item.TopLeft

	 onPaint: {
		var ctx = getContext("2d");
		ctx.reset();

		var scaleFactor = Math.max(0.01, diagram.scaleFactor);
		if (tiledViewport)
			ctx.scale(scaleFactor, scaleFactor);

		var gridStep = 10 * Math.max(1, Math.ceil(8 / (10 * scaleFactor)));
		ctx.setLineDash([1 / scaleFactor, 9 / scaleFactor]);
		ctx.lineWidth = 0.75 / scaleFactor;
		ctx.strokeStyle = darkTheme ? "#273442" : "#dedcd5";

		var firstX = Math.ceil((viewOriginX + 0.001) / gridStep) * gridStep;
		var firstY = Math.ceil((viewOriginY + 0.001) / gridStep) * gridStep;
		var tileWidth = tiledViewport ? canvasViewport.width / scaleFactor : width;
		var tileHeight = tiledViewport ? canvasViewport.height / scaleFactor : height;

		for (var gridX = firstX; gridX < viewOriginX + tileWidth; gridX += gridStep) {
			ctx.beginPath();
			ctx.moveTo(gridX - viewOriginX, 0);
			ctx.lineTo(gridX - viewOriginX, tileHeight);
			ctx.stroke();
		}
		for (var gridY = firstY; gridY < viewOriginY + tileHeight; gridY += gridStep) {
			ctx.beginPath();
			ctx.moveTo(0, gridY - viewOriginY);
			ctx.lineTo(tileWidth, gridY - viewOriginY);
			ctx.stroke();
		}
	}

	 onWidthChanged: requestPaint()
	 onHeightChanged: requestPaint()
	 onXChanged: requestPaint()
	 onYChanged: requestPaint()
}
