//
// Created by karol on 06/12/2026.
//
//
// Created by karol on 06/12/2026.
//
#include <thread>


#include <gtest/gtest.h>
#include "BoundedQueue.h"
#include "../cmake-build-release/_deps/googletest-src/googletest/include/gtest/gtest.h"

// One thread: elements come out in the same order they went in.
TEST(BoundedQueueTest, KeepsFifoOrder) {
    BoundedQueue<int> q(4);
    EXPECT_TRUE(q.push(1));
    EXPECT_TRUE(q.push(2));
    EXPECT_TRUE(q.push(3));

    EXPECT_EQ(q.pop(), 1);
    EXPECT_EQ(q.pop(), 2);
    EXPECT_EQ(q.pop(), 3);
}

// After close(), pop() still returns what is left, and only then reports the end.
TEST(BoundedQueueTest, PopDrainsRemainingItemsAfterClose) {
    BoundedQueue<int> q(4);
    q.push(10);
    q.push(20);
    q.close();

    EXPECT_EQ(q.pop(), 10);
    EXPECT_EQ(q.pop(), 20);
    EXPECT_FALSE(q.pop().has_value());
    EXPECT_FALSE(q.pop().has_value());  // keeps reporting the end, does not block
}

// After close(), push() refuses new elements.
TEST(BoundedQueueTest, PushFailsAfterClose) {
    BoundedQueue<int> q(4);
    q.close();

    EXPECT_FALSE(q.push(1));
    EXPECT_FALSE(q.pop().has_value());
}

// Two threads: the producer is much faster than the queue capacity allows,
// so it has to wait. Every element must arrive exactly once.
TEST(BoundedQueueTest, ProducerConsumerTransfersEverything) {
    constexpr int N = 10000;
    BoundedQueue<int> q(4);

    std::thread producer([&] {
        for (int i = 1; i <= N; ++i) {
            q.push(i);
        }
        q.close();
    });

    long long sum = 0;
    int count = 0;
    int previous = 0;
    bool inOrder = true;
    while (auto item = q.pop()) {
        sum += *item;
        ++count;
        if (*item != previous + 1) inOrder = false;
        previous = *item;
    }
    producer.join();

    EXPECT_EQ(count, N);
    EXPECT_EQ(sum, static_cast<long long>(N) * (N + 1) / 2);  // 50005000
    EXPECT_TRUE(inOrder);
}

// The consumer stops early (like pressing ESC). The producer, which is blocked
// on a full queue, must wake up and finish instead of hanging forever.
TEST(BoundedQueueTest, ConsumerCloseStopsBlockedProducer) {
    BoundedQueue<int> q(2);
    int pushed = 0;

    std::thread producer([&] {
        for (int i = 0; i < 1000; ++i) {
            if (!q.push(i)) break;
            ++pushed;
        }
    });

    EXPECT_EQ(q.pop(), 0);
    EXPECT_EQ(q.pop(), 1);
    q.close();
    producer.join();  // the test hangs here if close() does not wake the producer

    EXPECT_LT(pushed, 1000);
}