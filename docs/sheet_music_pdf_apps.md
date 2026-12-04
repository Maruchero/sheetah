# Sheet Music PDF Readers with Handwriting & Facial Gesture Page Turning

## Overview
This document compiles the research findings for PDF sheet music readers that support:
1. **Handwritten annotations** on scores (via stylus, digital pen, or touch).
2. **Hands-free page turning via facial expressions** (smiling, blinking, or winking), either natively integrated or via a plugin/background utility.
3. Compatibility with **Linux** (preferred) and **Windows** (including Wine/container considerations).

---

## 1. Top Dedicated App: MobileSheets (Zubersoft)

* **Website:** [zubersoft.com/mobilesheets](https://www.zubersoft.com/mobilesheets/)
* **Platforms:** Windows 10/11, Android, iPadOS, macOS, ChromeOS.
* **Pricing:** One-time purchase (~$15), free trial available.

### Features
* **Handwriting & Annotations:** Comprehensive annotation suite designed for musicians. Includes active stylus/pen support with pressure sensitivity and palm rejection, freehand drawing, highlighters, erasers, and an extensive palette of musical stamps (clefs, accidentals, dynamics, fermatas, codas).
* **Integrated Facial Gesture Page Turning:** Features built-in webcam face tracking. You can map page turns to facial expressions:
  * **Smile** (broad smile triggers page turn)
  * **Mouth opening** (open mouth triggers page turn)
* **Other Hands-Free Controls:** Native support for Bluetooth/USB page-turn pedals (AirTurn, PageFlip), MIDI controllers, and timed auto-scroll.

### Linux Compatibility Breakdown
* **Windows Version via Wine:** The Windows version is built using modern Windows UWP/WinRT APIs. Running it directly through standard Wine or Proton on Linux is generally non-functional.
* **Android Version via Waydroid (Recommended for Linux):** Zubersoft sells a direct Android APK on their website. Running this Android build on Linux via **[Waydroid](https://waydroid.net/)** runs directly on the Linux kernel with hardware GPU acceleration, touchscreen/stylus support, and webcam passthrough.

---

## 2. The Linux-Native Route: Xournal++ + MediaPipe Face Tracker

On Linux, the most robust and responsive workflow is combining a dedicated, native handwritten PDF annotator with a lightweight background facial gesture daemon. Since Linux PDF readers advance pages using standard keypresses (`Page_Down`, `Right Arrow`, or `Spacebar`), a small background process can trigger page turns for any PDF reader.

### A. The PDF Handwriting App
* **[Xournal++](https://xournalpp.github.io/):**
  * The premier open-source handwriting and PDF annotation software on Linux.
  * Native support for Wacom tablets, active styluses (pressure sensitivity, eraser buttons), palm rejection, layer management, and bookmarks.
  * Navigates pages via standard `Page_Down` / `Page_Up` keys.
* **Alternative: [Rnote](https://rnote.flxzt.net/):**
  * Modern GTK4/libadwaita vector sketching and PDF annotation app available as a Flatpak.

### B. Background Facial Gesture Daemon (Python + MediaPipe)
Google’s **MediaPipe Face Mesh** provides pre-calculated blendshapes and facial landmarks that detect smiling and eye closure in real time with very low CPU/GPU overhead.

#### Standalone Script (`face_page_turner.py`)
```python
#!/usr/bin/env python3
"""
Facial Gesture Page Turner for Sheet Music (Linux & Windows)
Detects smiles and winks/blinks via webcam and sends Page_Down keystrokes.
"""

import cv2
import mediapipe as mp
import pyautogui
import time

# Initialize MediaPipe Face Mesh
mp_face_mesh = mp.solutions.face_mesh
face_mesh = mp_face_mesh.FaceMesh(
    max_num_faces=1,
    refine_landmarks=True,
    min_detection_confidence=0.6,
    min_tracking_confidence=0.6
)

cap = cv2.VideoCapture(0)

# Cooldown settings (in seconds) to prevent multi-triggering
COOLDOWN_SEC = 1.2
last_turn_time = 0

def calculate_ear(landmarks, eye_indices):
    """Calculates Eye Aspect Ratio (EAR) to detect winks/blinks."""
    p2_p6 = abs(landmarks[eye_indices[1]].y - landmarks[eye_indices[5]].y)
    p3_p5 = abs(landmarks[eye_indices[2]].y - landmarks[eye_indices[4]].y)
    p1_p4 = abs(landmarks[eye_indices[0]].x - landmarks[eye_indices[3]].x)
    return (p2_p6 + p3_p5) / (2.0 * p1_p4) if p1_p4 != 0 else 0

print("Starting Face Page Turner... Press 'q' in preview window to exit.")

while cap.isOpened():
    ret, frame = cap.read()
    if not ret:
        break

    frame_rgb = cv2.cvtColor(frame, cv2.COLOR_BGR2RGB)
    results = face_mesh.process(frame_rgb)
    now = time.time()

    if results.multi_face_landmarks and (now - last_turn_time > COOLDOWN_SEC):
        lm = results.multi_face_landmarks[0].landmark

        # 1. Smile Detection: ratio of mouth width to outer eye distance
        mouth_width = abs(lm[61].x - lm[291].x)
        face_width = abs(lm[234].x - lm[454].x)
        smile_ratio = mouth_width / face_width

        # 2. Blink/Wink Detection: Right eye landmark indices
        right_eye_ear = calculate_ear(lm, [33, 160, 158, 133, 153, 144])

        # Adjust thresholds to personal comfort and camera distance:
        if smile_ratio > 0.48:
            pyautogui.press('pagedown')
            print(">> [Event] Smile detected -> Next Page")
            last_turn_time = now
        elif right_eye_ear < 0.15:
            pyautogui.press('pagedown')
            print(">> [Event] Right-eye wink detected -> Next Page")
            last_turn_time = now

    # Display preview window (press 'q' to quit)
    cv2.imshow('Face Page Turner (Webcam Feed)', frame)
    if cv2.waitKey(5) & 0xFF == ord('q'):
        break

cap.release()
cv2.destroyAllWindows()
```

#### Setup & Requirements
```bash
pip install opencv-python mediapipe pyautogui
```
> **Wayland Note:** If running under a Wayland session where `pyautogui` global hotkeys may be restricted by the compositor, trigger the key via low-level kernel injection using `python-uinput` or `ydotool` (e.g. `ydotool key 109:1 109:0`).

---

## 3. Reference: iOS / iPad Ecosystem

For comparison, iOS has several apps utilizing Apple's TrueDepth/ARKit front cameras for facial page turns:
* **[Piascore](https://piascore.com/):** Integrates "Smart Turning" with options for **winking** or **smiling**, combined with Apple Pencil annotations.
* **[Face Page Turner+](https://apps.apple.com/app/face-page-turner/id1552399201):** Standalone face-tracking score viewer supporting smiles, blinks, and head tilts.
* **[forScore](https://forscore.co/):** Industry standard on iPad; supports head turns and mouth gestures.

---

## 4. Comparison Summary

| Solution | Platform | Handwriting Quality | Facial Gesture Page Turning | Setup Difficulty |
| :--- | :--- | :--- | :--- | :--- |
| **MobileSheets** | Windows / Android (Waydroid on Linux) | Excellent (Active stylus, pressure, musical stamps) | Built-in (Smile, open mouth) | Out-of-the-box on Windows; Moderate on Linux (Waydroid) |
| **Xournal++ + MediaPipe Script** | Linux / Windows (Native) | Best-in-class open source (Sub-millisecond latency, layers) | Custom Python daemon (Smile, wink, blink) | Low (Run Python script alongside viewer) |
| **Piascore / Face Page Turner+** | iPadOS / iOS | Excellent (Apple Pencil) | Built-in (Smile, wink, blink) | Out-of-the-box (Apple hardware only) |

---

## 5. Practical Performance Tips for Musicians
1. **Lighting:** Front-facing webcam tracking requires uniform lighting on your face. Avoid strong backlights or playing in dim performance venues without a music stand light directed toward you.
2. **Winking vs. Blinking:** Natural involuntary blinking can cause false page turns if blinking detection is too sensitive. Using **winks** (single eye) or **smiles** with a calibrated threshold produces significantly fewer false positives.
3. **Cooldown Timers:** Ensure the script or app has a 1.0–1.5 second cooldown between triggers to prevent accidental double-page skips.
