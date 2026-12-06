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
frame -> resize -> grayscale -> blur -> background model -> opening + closing
      -> connected components -> merge boxes -> tracker -> drawing
```

1. **Resize and grayscale.** The frame is downscaled to a fixed width (960 px), so all
   pixel-based parameters mean the same thing for every video, then converted to one 8-bit
   channel.
2. **Gaussian blur** (5x5) removes most of the camera noise before any comparison.
3. **Background model** (`BackgroundModel`). For every pixel the program keeps a running
   average of its brightness:

   ```
   background = (1 - alpha) * background + alpha * pixel
   ```

   A pixel is marked as motion when `|pixel - background| > threshold`. The result is a
   binary mask (255 = motion, 0 = background). Slow lighting changes are absorbed by the
   background, fast movement is not. The model is initialised from a sample of the first
   frames of the video.
4. **Morphology** (`Morphology`). A small opening (erosion, then dilation) removes isolated
   noise pixels, and a closing (dilation, then erosion) fills holes inside moving objects
   (for example car windows), so one object does not fall apart into several blobs.
   Both operations are written by hand, are separable (a vertical and a horizontal pass
   instead of a full 2D window) and are written so that the compiler can vectorise them
   (see [Performance](#performance)).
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
| Morphology (separable)| O(W * H * k), k = window size (instead of O(W * H * k^2))   |
| Connected components  | O(W * H), every pixel is visited once                       |
| Box merging           | O(n^3) worst case, n = number of boxes (small in practice)  |
| Tracker               | O(T * D * log(T * D)), T tracks, D detections               |

### Parameters

The values below are the ones used in `main.cpp`, tuned for a processed frame width of 960 px.

| Parameter       | Meaning                                                       | Value |
|-----------------|---------------------------------------------------------------|-------|
| `WORK_WIDTH`    | width the frame is resized to before processing               | 960   |
| `alpha`         | how fast the background adapts (0-1)                          | 0.02  |
| `threshold`     | minimum brightness difference counted as motion               | 35    |
| blur window     | Gaussian blur window size                                     | 5x5   |
| opening window  | removes isolated noise pixels                                 | 3     |
| closing window  | fills holes inside objects                                    | 9     |
| `minArea`       | minimum object size in pixels                                 | 250   |
| `mergeDistance` | boxes closer than this (px) are merged                        | 5     |
| `maxDistance`   | maximum centre distance for matching a track with a detection | 50    |
| `maxMissed`     | frames a track survives without a match                       | 8     |

All distances and sizes are in pixels, so they depend on the resolution of the processed frame.

## Project structure

```
MotionDetectionWithTracking/
├── CMakeLists.txt
├── .github/workflows/ci.yml
├── include/
│   ├── Box.h
│   ├── BackgroundModel.h
│   ├── BoundedQueue.h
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

Build (use Release, the timings below are meaningless in Debug):

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```

Run on a video file (press `ESC` to quit):

```bash
./build/motion_detector path/to/video.mp4
```

When the program ends it prints the average time of every stage per frame.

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

Every stage is timed separately with `std::chrono::steady_clock` and averaged over all frames
of the video. Release build, processed width 960 px, single thread.

Test machine: AMD Ryzen 7 5700U (8 cores / 16 threads), source video: 1920 x 1080, 13 seconds.

| Stage                                  | Average time per frame |
|----------------------------------------|------------------------|
| Reading and decoding a frame (`cap.read`) | 23.6 ms             |
| Resize + grayscale + blur              | 0.84 ms                |
| Background model                       | 1.98 ms                |
| Morphology (opening 3 + closing 9)     | 1.29 ms                |
| Connected components                   | 1.28 ms                |
| Box merging                            | < 0.01 ms              |
| Tracker                                | < 0.01 ms              |
| Drawing                                | 0.15 ms                |

The detection and tracking algorithm itself takes about **5.4 ms per frame** (around 185 FPS).
Most of the frame time is now spent decoding the video, not in my code.

Processing time per frame for two processed widths. "Processing" is everything except
reading and decoding the video; "whole loop" also includes `cap.read` (about 24 ms for this
1080p video) and displaying the windows, which is what the program shows on screen.

| Processed width | Processing, before optimisation | Processing, after optimisation | Whole loop, after optimisation |
|-----------------|---------------------------------|--------------------------------|--------------------------------|
| 960 px          | 33 ms (~30 FPS)                 | 5.4 ms (~185 FPS)              | ~30 ms (~33 FPS)               |
| 1920 px         | 125 ms (~8 FPS)                 | 21 ms (~48 FPS)                | ~45 ms (~22 FPS)               |

At 1920 px the whole loop is roughly `cap.read` + processing (24 ms + 21 ms), because both
run one after another on the same thread.

### Optimising morphology: 27.4 ms -> 1.3 ms (about 21x)

The first measurement showed that morphology took **27.4 ms**, about 85% of the processing
time. The algorithm was already separable, but the inner loop went over the neighbours of a
single pixel:

```cpp
for (int x = 0; x < cols; ++x)            // every pixel
    for (int dx = -half; dx <= half; ++dx) // check its neighbours
        if (inside the image) maxVal = std::max(maxVal, row[x + dx]);
```

The inner loop was short (3 or 9 iterations) and had a branch in every iteration, so the
compiler could not vectorise it. The new version swaps the loops: for every neighbour offset
it processes the whole row at once.

```cpp
for (int dx = -half; dx <= half; ++dx)                 // every offset
    for (int x = xBegin; x < xEnd; ++x)                 // the whole row, no branches
        out[x] = std::max(out[x], in[x + dx]);
```

The result is identical (the maximum over the same window), image borders are handled once
per row by clamping the loop range, and the inner loop now runs over contiguous memory
without any condition. The compiler turns it into SIMD instructions that process many pixels
with one instruction. The vertical pass works the same way, combining whole rows
`y - half ... y + half`. The unit tests for morphology pass unchanged, which confirms that
the output did not change.

### Concurrency: reader thread with a bounded queue

After the morphology optimisation, reading and decoding the video took most of the frame
time, so parallelising the image processing stages would give little gain (Amdahl's law).
Instead, decoding and processing now run at the same time (producer-consumer):

```
reader thread:  read(1) read(2) read(3) read(4) ...   --push-->  [ BoundedQueue ]
main thread:            proc(1) proc(2) proc(3) ...   <--pop---  [ BoundedQueue ]
```

- `BoundedQueue<T>` (`include/BoundedQueue.h`) is a thread-safe queue written by hand with
  `std::mutex` and two `std::condition_variable`s (`not_full`, `not_empty`).
- It has a fixed capacity (4 frames), so the reader cannot fill the memory with decoded
  frames when processing is slower.
- `close()` ends the work cleanly in both directions: the reader closes the queue at the end
  of the video, and the main thread closes it when the user presses `ESC`, so the reader stops
  instead of waiting forever on a full queue. After `close()`, `pop()` still returns the
  frames that are left and only then reports the end.
- The main thread keeps all OpenCV GUI calls (`imshow`, `waitKey`), which must run on the main
  thread.

End-to-end FPS (the whole loop, including reading, processing and display), measured with
`waitKey(1)` so the loop is not slowed down to the video frame rate:

| Processed width | Single thread | Reader thread + queue | Gain  |
|-----------------|---------------|-----------------------|-------|
| 960 px          | 34.1 FPS      | 46.5 FPS              | +36%  |
| 1920 px         | 23.9 FPS      | 38.1 FPS              | +60%  |

With the reader thread, the frame time is roughly the slower of the two stages instead of
their sum. At 960 px the loop now runs at about 21.5 ms per frame, which is about the time
needed to decode one frame, so the bottleneck is now video decoding, not the detection code.
The gain is larger at 1920 px because processing takes longer there, so more of it is hidden
behind decoding.

The individual stages became slightly slower with the reader thread (for example morphology
at 960 px went from 1.28 ms to 1.64 ms), because the decoder now runs at the same time and
competes for CPU cache and memory bandwidth. Each stage is a little slower, but the whole
loop is much faster.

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
- [x] Stage 5: noise handling (blur, opening and closing, merging nearby boxes)
- [x] Stage 6: object tracking with stable IDs, trails and per-ID colours
- [x] Continuous integration (GitHub Actions)
- [x] Performance measurements per stage
- [x] Vectorisation-friendly morphology (27.4 ms -> 1.3 ms)
- [x] Concurrency: reader thread with a bounded queue (producer-consumer), +36-60% FPS
- [x] Unit tests for `BoundedQueue` and a ThreadSanitizer build in CI
- [ ] Stage 7: events, for example counting objects that cross a virtual line
- [ ] Region of interest, to ignore areas without relevant motion (sky, bushes)
- [ ] Better assignment: Hungarian algorithm, Kalman filter
