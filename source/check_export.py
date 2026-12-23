"""Check the encoded cloud break with Python 3 and FFmpeg, no image packages."""
from math import atan, atan2, degrees
from pathlib import Path
from statistics import mean
from subprocess import Popen, PIPE

clip = Path(__file__).resolve().parent.parent / 'Departure-Takeoff.mp4'
# At 1:21 a region around the centre cabin window excludes the other two.
# A moving search area follows its expected position. Use the bright pixels
# inside it to measure the actual motion, independent of the 3D geometry.
def window(frame, dt):
    x0, y0 = round(738+29.76*dt), round(289-8.95*dt)
    dots = [(x,y) for x in range(x0-24,x0+25) for y in range(y0-26,y0+27)
            if frame[y*1000+x] > 205]
    if len(dots) < 200:
        raise ValueError("Lost the illuminated cabin window")
    return tuple(map(mean,zip(*dots)))


def exhaust(frame):
    # Fit a line to the luminance centroids in the bright wake. The band
    # excludes the sun and cabin, and spans both sides of the central jet.
    samples = []
    for x in range(50,415,4):
        y = round(400.2+.3006*(554.42-x))
        weights = [max(0,frame[(y+k)*1000+x]-217)**2 for k in range(-42,43)]
        if sum(weights) > 100:
            offset = sum((j-42)*w for j,w in enumerate(weights))/sum(weights)
            samples.append((x,y+offset))
    if len(samples) < 50:
        raise ValueError("Lost the plume")
    xm, ym = map(mean,zip(*samples))
    slope = sum((x-xm)*(ym-y) for x,y in samples)/sum((x-xm)**2 for x,y in samples)
    return degrees(atan(slope))


points, jets = [], []
cmd = ['ffmpeg','-v','error','-ss','24.5','-i',str(clip),'-frames:v','97',
       '-vf','crop=1000:620:0:160','-pix_fmt','gray','-f','rawvideo','-']
with Popen(cmd,stdout=PIPE) as proc:
    for i in range(97):
        frame = proc.stdout.read(620000)
        if len(frame) != 620000:
            raise ValueError("Incomplete frame")
        points.append(window(frame,i/24-1.5))
        jets.append(exhaust(frame))
    if proc.wait():
        raise RuntimeError("Decode failed")

for i in range(0,96,24):
    x,y = points[i]
    xx,yy = points[i+24]
    motion = degrees(atan2(y-yy,xx-x))
    angle = mean(jets[i:i+24])
    print(f"{79.5+i/24:.1f}–{80.5+i/24:.1f}s  window {motion:.2f}°  wake {angle:.2f}°")
    if xx <= x or yy >= y or abs(angle-motion) > 1:
        raise ValueError("Check the direction of flight in the export")
