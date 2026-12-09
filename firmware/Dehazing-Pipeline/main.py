# dehaze_stream.py
from flask import Flask, Response
from picamera2 import Picamera2
import cv2, numpy as np, time

# ---------- fast DCP dehaze (box-filter transmission, no scipy) ----------
def dark_channel(img, patch=15):
    min_ch = cv2.min(cv2.min(img[:,:,0], img[:,:,1]), img[:,:,2])
    k = cv2.getStructuringElement(cv2.MORPH_RECT, (patch, patch))
    return cv2.erode(min_ch, k)

def dehaze(bgr, omega=0.95, t0=0.1, patch=15):
    I = bgr.astype(np.float32) / 255.0
    dark = dark_channel(I, patch)
    n = max(int(dark.size * 0.001), 1)
    idx = np.argpartition(dark.ravel(), -n)[-n:]
    A = I.reshape(-1, 3)[idx].max(axis=0)            # atmospheric light
    t = 1 - omega * dark_channel(I / A, patch)
    t = cv2.boxFilter(t, cv2.CV_32F, (41, 41))       # cheap transmission refine
    t = np.clip(t, t0, 1.0)
    J = (I - A) / t[..., None] + A
    return np.clip(J * 255, 0, 255).astype(np.uint8)

# ---------- camera ----------
app = Flask(__name__)
picam2 = Picamera2()
picam2.configure(picam2.create_video_configuration(
    main={"size": (640, 480), "format": "RGB888"}))
picam2.start(); time.sleep(1)

def frames():
    while True:
        frame = picam2.capture_array()
        frame = cv2.cvtColor(frame, cv2.COLOR_RGB2BGR)   # see color note below
        out = dehaze(frame)
        ok, jpg = cv2.imencode('.jpg', out, [cv2.IMWRITE_JPEG_QUALITY, 80])
        if ok:
            yield (b'--frame\r\nContent-Type: image/jpeg\r\n\r\n'
                   + jpg.tobytes() + b'\r\n')

@app.route('/')
def index(): return '<img src="/stream" style="width:100%">'

@app.route('/stream')
def stream():
    return Response(frames(),
                    mimetype='multipart/x-mixed-replace; boundary=frame')

app.run(host='0.0.0.0', port=5000)