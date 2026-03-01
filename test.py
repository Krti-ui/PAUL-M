import cv2
import mediapipe as mp
from mediapipe.tasks import python
from mediapipe.tasks.python import vision
import serial
import time

try:
    arduino = serial.Serial('COM7', 115200, timeout=0.05)
    time.sleep(2)
    print("Connected to Arduino.")
except:
    print("Check Arduino connection or COM port.")
    arduino = None

base_options = python.BaseOptions(model_asset_path='blaze_face_short_range.tflite')
options = vision.FaceDetectorOptions(
    base_options=base_options,
    running_mode=vision.RunningMode.VIDEO,
    min_detection_confidence=0.6)

detector = vision.FaceDetector.create_from_options(options)

cap = cv2.VideoCapture(1)

FRAME_W = int(cap.get(cv2.CAP_PROP_FRAME_WIDTH))
FRAME_H = int(cap.get(cv2.CAP_PROP_FRAME_HEIGHT))
if FRAME_W == 0:
    FRAME_W, FRAME_H = 640, 480

CENTER_X = FRAME_W // 2
CENTER_Y = FRAME_H // 2

PAN_MIN,  PAN_MAX  = 10, 170
TILT_MIN, TILT_MAX = 30, 150

pan_angle  = 90.0
tilt_angle = 90.0

last_face_x = CENTER_X
last_face_y = CENTER_Y

def adaptive_smooth(current, target, min_smooth=0.05, max_smooth=0.12, threshold=40):
    error = abs(target - current)
    if error > threshold:
        return max_smooth
    else:
        return min_smooth + (error / threshold) * (max_smooth - min_smooth)

print("Starting FPV Gimbal. Press 'q' to quit.")

while cap.isOpened():
    success, frame = cap.read()
    if not success:
        break

    frame = cv2.flip(frame, 1)

    rgb_frame = cv2.cvtColor(frame, cv2.COLOR_BGR2RGB)
    mp_image = mp.Image(image_format=mp.ImageFormat.SRGB, data=rgb_frame)

    timestamp = int(time.time() * 1000)
    result = detector.detect_for_video(mp_image, timestamp)

    if result.detections:
        detection = result.detections[0]
        bbox = detection.bounding_box

        face_x = int(bbox.origin_x + (bbox.width / 2))
        face_y = int(bbox.origin_y + (bbox.height / 2))

        face_x = int(last_face_x * 0.5 + face_x * 0.5)
        face_y = int(last_face_y * 0.5 + face_y * 0.5)
        last_face_x = face_x
        last_face_y = face_y

        target_pan  = PAN_MIN  + (face_x / FRAME_W) * (PAN_MAX  - PAN_MIN)
        target_tilt = TILT_MAX - (face_y / FRAME_H) * (TILT_MAX - TILT_MIN)

        pan_smooth  = adaptive_smooth(pan_angle,  target_pan)
        tilt_smooth = adaptive_smooth(tilt_angle, target_tilt)

        pan_angle  += (target_pan  - pan_angle)  * pan_smooth
        tilt_angle += (target_tilt - tilt_angle) * tilt_smooth

        pan_angle  = max(PAN_MIN,  min(PAN_MAX,  pan_angle))
        tilt_angle = max(TILT_MIN, min(TILT_MAX, tilt_angle))

        if arduino:
            arduino.write(f"P{int(pan_angle)}T{int(tilt_angle)}\n".encode())

        print(f"Face: ({face_x}, {face_y}) | Target: P{int(target_pan)} T{int(target_tilt)} | Sent: P{int(pan_angle)} T{int(tilt_angle)}")

        cv2.rectangle(frame,
                      (bbox.origin_x, bbox.origin_y),
                      (bbox.origin_x + bbox.width, bbox.origin_y + bbox.height),
                      (255, 0, 255), 2)
        cv2.circle(frame, (face_x, face_y), 5, (0, 255, 0), -1)
        cv2.line(frame, (CENTER_X, CENTER_Y), (face_x, face_y), (255, 0, 0), 2)

    cv2.imshow('FPV Tracking Gimbal', frame)

    if cv2.waitKey(1) & 0xFF == ord('q'):
        break

cap.release()
cv2.destroyAllWindows()
if arduino:
    arduino.close()