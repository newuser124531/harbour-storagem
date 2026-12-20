import QtQuick 2.0

// Small original vector glyphs. No dependence on optional theme icon names.
Canvas {
    id: glyph
    property string kind: "document"
    property color ink: "white"
    width: 32; height: width
    onKindChanged: requestPaint()
    onInkChanged: requestPaint()
    onWidthChanged: requestPaint()
    onHeightChanged: requestPaint()
    onPaint: {
        var c = getContext("2d")
        c.clearRect(0,0,width,height)
        c.save(); c.scale(width/24,height/24)
        c.strokeStyle=ink; c.fillStyle=ink; c.lineWidth=1.65; c.lineJoin="round"; c.lineCap="round"
        function path(points, close) {
            c.beginPath();c.moveTo(points[0][0],points[0][1]);for(var i=1;i<points.length;++i)c.lineTo(points[i][0],points[i][1]);if(close)c.closePath();c.stroke()
        }
        function circle(x,y,r,fill) {c.beginPath();c.arc(x,y,r,0,2*Math.PI);if(fill)c.fill();else c.stroke()}
        function rect(x,y,w,h) {c.strokeRect(x,y,w,h)}
        switch(kind) {
        case "home": path([[3,10],[12,3],[21,10],[21,21],[15,21],[15,14],[9,14],[9,21],[3,21],[3,10]],false);break
        case "folder": path([[3,6],[9,6],[11,8],[21,8],[21,20],[3,20]],true);break
        case "image": rect(3,4,18,16);circle(8,9,2,false);path([[3,17],[9,12],[13,15],[17,10],[21,15]],false);break
        case "video": rect(3,5,18,14);path([[10,8],[16,12],[10,16]],true);break
        case "audio": path([[9,17],[9,5],[20,3],[20,15]],false);circle(6,18,3,false);circle(17,16,3,false);break
        case "menu": path([[4,6],[20,6]],false);path([[4,12],[20,12]],false);path([[4,18],[20,18]],false);break
        case "more": circle(5,12,1.6,true);circle(12,12,1.6,true);circle(19,12,1.6,true);break
        case "search": circle(10,10,6,false);path([[14.5,14.5],[21,21]],false);break
        case "back": path([[14,4],[6,12],[14,20]],false);break
        case "next": path([[9,4],[17,12],[9,20]],false);break
        case "plus": path([[12,4],[12,20]],false);path([[4,12],[20,12]],false);break
        case "close": path([[6,6],[18,18]],false);path([[18,6],[6,18]],false);break
        case "check": path([[4,12],[9,17],[20,6]],false);break
        case "heart": c.beginPath();c.moveTo(12,20);c.bezierCurveTo(0,12,2,3,8,4);c.quadraticCurveTo(11,4,12,7);c.quadraticCurveTo(14,4,17,4);c.bezierCurveTo(23,3,24,12,12,20);c.stroke();break
        case "trash": path([[4,7],[20,7]],false);path([[9,7],[9,4],[15,4],[15,7]],false);path([[6,7],[7,21],[17,21],[18,7]],false);path([[10,10],[10,17]],false);path([[14,10],[14,17]],false);break
        case "upload": path([[12,16],[12,3],[7,8]],false);path([[12,3],[17,8]],false);path([[4,16],[4,21],[20,21],[20,16]],false);break
        case "transfers": path([[8,20],[8,4],[4,8]],false);path([[8,4],[12,8]],false);path([[16,4],[16,20],[12,16]],false);path([[16,20],[20,16]],false);break
        case "download": path([[12,3],[12,16],[7,11]],false);path([[12,16],[17,11]],false);path([[4,16],[4,21],[20,21],[20,16]],false);break
        case "grid": rect(3,3,7,7);rect(14,3,7,7);rect(3,14,7,7);rect(14,14,7,7);break
        case "list": path([[8,5],[21,5]],false);path([[8,12],[21,12]],false);path([[8,19],[21,19]],false);circle(4,5,1,true);circle(4,12,1,true);circle(4,19,1,true);break
        case "sort": path([[4,5],[19,5]],false);path([[4,12],[15,12]],false);path([[4,19],[10,19]],false);break
        case "info": circle(12,12,9,false);circle(12,7,0.8,true);path([[12,11],[12,17]],false);break
        case "sync": c.beginPath();c.arc(12,12,8,-2.6,0);c.stroke();c.beginPath();c.arc(12,12,8,0.55,Math.PI);c.stroke();path([[16,8],[20,12],[22,7]],false);path([[2,17],[4,12],[8,16]],false);break
        case "link": path([[9,15],[15,9]],false);path([[8,10],[5,13],[5,17],[7,19],[11,19],[14,16]],false);path([[10,8],[13,5],[17,5],[19,7],[19,11],[16,14]],false);break
        case "lock": rect(5,10,14,11);c.beginPath();c.arc(12,10,4,Math.PI,2*Math.PI);c.stroke();circle(12,15,1,true);break
        case "user": circle(12,7,4,false);c.beginPath();c.moveTo(4,21);c.quadraticCurveTo(4,13,12,13);c.quadraticCurveTo(20,13,20,21);c.stroke();break
        case "storage": rect(3,5,18,14);path([[3,14],[21,14]],false);circle(17,16.5,0.7,true);break
        case "copy": rect(8,8,12,13);path([[5,17],[3,17],[3,3],[16,3],[16,5]],false);break
        case "move": path([[12,3],[12,21]],false);path([[3,12],[21,12]],false);path([[9,6],[12,3],[15,6]],false);path([[9,18],[12,21],[15,18]],false);path([[6,9],[3,12],[6,15]],false);path([[18,9],[21,12],[18,15]],false);break
        case "edit": path([[4,20],[9,19],[21,7],[17,3],[5,15]],true);path([[14,6],[18,10]],false);break
        case "settings": circle(12,12,3,false);circle(12,12,8,false);for(var j=0;j<8;j++){var a=j*Math.PI/4;path([[12+8*Math.cos(a),12+8*Math.sin(a)],[12+10*Math.cos(a),12+10*Math.sin(a)]],false)}break
        default:
            path([[5,3],[14,3],[19,8],[19,21],[5,21]],true);path([[14,3],[14,8],[19,8]],false)
            if(kind==="sheet"){rect(8,11,8,7);path([[12,11],[12,18]],false);path([[8,14.5],[16,14.5]],false)}
            else if(kind==="archive"){path([[11,4],[11,18],[14,18]],false)}
            else {path([[8,12],[16,12]],false);path([[8,16],[16,16]],false)}
        }
        c.restore()
    }
}
