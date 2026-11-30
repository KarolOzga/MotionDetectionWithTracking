# Motion Detection with Tracking

![CI](https://github.com/KarolOzga/MotionDetectionWithTracking/actions/workflows/ci.yml/badge.svg)

A C++17 project that detects and tracks moving objects in a video from a static camera.
The core algorithms (background model, morphology, connected components, box merging and
tracking) are implemented from scratch. OpenCV is used only for reading the video, resizing,
grayscale conversion, Gaussian blur and drawing.

![GIF](presentation.gif)

## How it works

Each frame goes through the following pipeline:

```
frame -> resize -> grayscale -> blur -> background model -> morphological closing
      -> connected components -> merge boxes -> tracker -> drawing
```

1. **Resize and grayscale.** The frame is downscaled to a fixed width, so all pixel-based
   parameters mean the same thing for every video, then converted to one 8-bit channel.
2. **Gaussian blur** (5x5) removes most of the camera noise before any comparison.
3. **Background model** (`BackgroundModel`). For every pixel the program keeps a running
   average of its brightness:

   ```
   background = (1 - alpha) * background + alpha * pixel
   ```

   A pixel is marked as motion when `|pixel - background| > threshold`. The result is a
   binary mask (255 = motion, 0 = background). Slow lighting changes are absorbed by the
   background, fast movement is not.
4. **Morphological closing** (`Morphology`). Dilation followed by erosion fills holes inside
   moving objects (for example car windows) so one object does not fall apart into several
   blobs. Both operations are written by hand and use separable passes (a horizontal and a
   vertical one) instead of a full 2D window.
5. **Connected components** (`ConnectedComponents::findObjects`). White pixels of the mask are
   grouped into objects with a BFS over 8-neighbourhood. For every object the program
   computes a bounding box and its area (number of pixels). Objects smaller than `minArea`
   are discarded as noise.
6. **Box merging** (`ConnectedComponents::mergeBoxes`). Boxes that overlap or are closer than
   `mergeDistance` are merged repeatedly until nothing changes, so chains of nearby boxes
   become one.
7. **Tracking** (`Tracker`). Every object gets a stable ID between frames:
   - all pairs (existing track, new detection) closer than `maxDistance` are collected,
   - pairs are sorted by distance and assigned greedily (the closest pair first, each track
     and detection used at most once),
   - unmatched tracks are kept for up to `maxMissed` frames, so an object that briefly
     disappears keeps its ID,
   - unmatched detections start new tracks,
   - only tracks seen at least 3 times are drawn, which hides one-frame noise.
8. **Visualisation.** Boxes, per-ID colours, ID labels, a trail of recent positions and a
   counter of tracked objects are drawn on the frame.

### Complexity

| Step                  | Cost per frame                                              |
|-----------------------|-------------------------------------------------------------|
| Background model      | O(W * H)                                                    |
| Closing (separable)   | O(W * H * k), k = window size (instead of O(W * H * k^2))   |
| Connected components  | O(W * H), every pixel is visited once                       |
| Box merging           | O(n^3) worst case, n = number of boxes (small in practice)  |
| Tracker               | O(T * D * log(T * D)), T tracks, D detections               |

### Parameters

The values below are the ones used in `main.cpp`, tuned for a frame width of 960 px.
<!-- TODO: double-check these against main.cpp before publishing -->

| Parameter       | Meaning                                                      | Value |
|-----------------|--------------------------------------------------------------|-------|
| `alpha`         | how fast the background adapts (0-1)                         | 0.02  |
| `threshold`     | minimum brightness difference counted as motion              | 30    |
| blur window     | Gaussian blur window size                                    | 5x5   |
| closing window  | size of the morphological closing window                     | 15    |
| `minArea`       | minimum object size in pixels                                | 250   |
| `mergeDistance` | boxes closer than this (px) are merged                       | 20    |
| `maxDistance`   | maximum centre distance for matching a track with a detection| 50    |
| `maxMissed`     | frames a track survives without a match                      | 8     |

All distances and sizes are in pixels, so they depend on the resolution of the processed frame.

## Project structure

```
MotionDetectionWithTracking/
├── CMakeLists.txt
├── .github/workflows/ci.yml
├── include/
│   ├── Box.h
│   ├── BackgroundModel.h
│   ├── ConnectedComponents.h
│   ├── Morphology.h
│   └── Tracker.h
├── src/
│   ├── main.cpp
│   ├── BackgroundModel.cpp
│   ├── ConnectedComponents.cpp
│   ├── Morphology.cpp
│   └── Tracker.cpp
└── tests/
    ├── test_connected_components.cpp
    ├── test_morphology.cpp
    └── test_tracker.cpp
```

The logic lives in a library (`motion_lib`) that is linked both into the program and into the
tests. `BackgroundModel` and `Tracker` are classes because they keep state between frames;
`Morphology` and `ConnectedComponents` are stateless, so they are namespaces with free
functions.

## Build and run

Requirements: a C++17 compiler, CMake 3.16+, OpenCV. On Fedora:

```bash
sudo dnf install gcc-c++ cmake opencv-devel
```

On Ubuntu:

```bash
sudo apt-get install build-essential cmake libopencv-dev
```

Build:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```

Run on a video file (press `ESC` to quit):

```bash
./build/motion_detector path/to/video.mp4
```

## Tests

Unit tests use GoogleTest (downloaded automatically by CMake) and run on small hand-made
inputs with known results.

```bash
ctest --test-dir build --output-on-failure
```

What is covered:

- **Connected components:** empty mask, single pixel, two separate objects, object touching
  the image border, diagonal pixels (one object with 8-connectivity), `minArea` filtering,
  merging of close objects.
- **Morphology:** dilation, erosion, opening and closing on small masks.
- **Tracker:** the same ID for an object moving between frames.

<!-- TODO: add tests for: two distant boxes get different IDs, a track survives a short
     disappearance, a track is dropped after maxMissed frames -->

Continuous integration (GitHub Actions) builds the project and runs the tests on every push.

## Performance

| Processed width | Time per frame | FPS |
|-----------------|----------------|-----|
| 960 px          | 33ms           | 32|
| 1920 px         | 125ms           | 8|

## Known limitations

- The camera must be static. Camera movement turns the whole frame into "motion".
- Shadows are detected as motion, because they change pixel brightness.
- Moving foliage and flickering light produce small false detections.
- In dense traffic, nearby objects are merged into one box, so the detector cannot separate
  vehicles driving right next to each other.
- Greedy matching can swap IDs when two objects cross each other. Optimal assignment
  (Hungarian algorithm) or a motion model (Kalman filter) would reduce this.
- Parameters are given in pixels and tuned by hand for a processed width of 960 px.

## Roadmap

- [x] Stage 1: read video, convert to grayscale, display
- [x] Stage 2: background model and motion mask
- [x] Stage 3: connected components and bounding boxes
- [x] Stage 4: unit tests (GoogleTest)
- [x] Stage 5: noise handling (blur, morphological closing, merging nearby boxes)
- [x] Stage 6: object tracking with stable IDs, trails and per-ID colours
- [x] Continuous integration (GitHub Actions)
- [x] Performance measurements (time per frame, FPS per resolution)
- [ ] Stage 7: events, for example counting objects that cross a virtual line
- [ ] Region of interest, to ignore areas without relevant motion (sky, bushes)
- [ ] Better assignment: Hungarian algorithm, Kalman filter
