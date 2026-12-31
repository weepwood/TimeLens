"""Offline reference experiment. Arguments: aw-core tree, Windrecorder tree, probe exe."""
import sys,runpy,subprocess,json,base64
from datetime import datetime, timezone,timedelta
from pathlib import Path
import numpy as np
import cv2
aw,wind,exe=sys.argv[1:]
sys.path.insert(0,aw)
heartbeat=runpy.run_path(str(Path(aw)/"aw_transform/heartbeats.py"))
Event=heartbeat["Event"]
base=datetime(2026,1,1,tzinfo=timezone.utc)
events=[Event(timestamp=base+timedelta(seconds=t),duration=0,data={"app":app})
        for t,app in [(0,'A'),(2,'A'),(4,'B'),(6,'B'),(20,'B')]]
result=heartbeat["heartbeat_reduce"](events,5)
print("ActivityWatch",[(v.data,v.duration.total_seconds()) for v in result])
assert len(result)==3
detector=runpy.run_path(str(Path(wind)/"windrecorder/capture.py"))["FrameChangeDetector"]()
data=json.loads(subprocess.check_output([exe],timeout=20))
img=cv2.imdecode(np.frombuffer(base64.b64decode(data['Image']),np.uint8),cv2.IMREAD_COLOR)
print("Windrecorder first",detector.compare(img))
detector.accept()
print("repeat",detector.compare(img.copy()),"blank",detector.compare(np.zeros_like(img)))
