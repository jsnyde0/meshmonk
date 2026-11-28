"""mm-63v probe: an out-of-range face index read by the C++ core must be reported by ASan.

On builds before 8cb650a (no face-index validation) ASan reports heap-buffer-overflow in
convert_matrices_to_mesh. From 8cb650a on, the core rejects the index first, so this script
must instead raise MeshMonkError: either outcome is green, a silent run is red.
"""

import numpy as np

import meshmonk

v = np.array([[0, 0, 0], [1, 0, 0], [0, 1, 0], [0, 0, 1]], dtype="float32")
n = np.tile(np.array([[0, 0, 1]], dtype="float32"), (4, 1))
feat = np.hstack([v, n])
faces = np.array([[0, 1, 2], [0, 1, 3], [0, 2, 3], [1, 2, 4]], dtype="int32")
flags = np.ones(4, dtype="float32")
print(meshmonk.__file__)
meshmonk.downsample_mesh(feat, faces, flags, downsample_ratio=0.5)
print("NO SANITIZER REPORT")
