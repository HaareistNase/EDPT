"""Run both profiles with EDPT_CAPTURE193=1. Save verify/frames193.raw
and the replay log under matching .raw and .txt names after each run."""
import sys
import numpy as np
from compare192 import read

def frames(name):
    read(name+'.txt')
    return np.memmap(name+'.raw', dtype=np.uint8, mode='r').reshape(16,2160,3840,4)

def compare(ref, test):
    histogram = np.zeros(256, dtype=np.int64)
    changed = lost = 0
    for i, (a,b) in enumerate(zip(ref,test)):
        ids = np.count_nonzero(a[:,:,3] != b[:,:,3])
        missing = np.count_nonzero((a[:,:,3] == 69) & (b[:,:,3] == 0))
        changed += ids
        lost += missing
        delta = np.abs(a[:,:,:3].astype(np.int16)-b[:,:,:3]).max(axis=2)
        histogram += np.bincount(delta.ravel(), minlength=256)
        print(i, "IDs", ids, "lost", missing, "RGB >8", np.count_nonzero(delta>8), "max", delta.max())
    print("IDs changed", changed, "lost", lost, "mean max channel", histogram @ np.arange(256)/histogram.sum(),
          "RGB >8 percent", histogram[9:].sum()*100/histogram.sum(), "max", np.flatnonzero(histogram)[-1])

if __name__ == '__main__':
    a,b = sys.argv[1:]
    compare(frames(a),frames(b))
