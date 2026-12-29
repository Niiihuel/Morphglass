//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

package io.github.niiihuel.morphglass;

final class FrameTimesTests {
    private static void expect(String display, FrameTimes times, long presentation, long deadline) {
        if (times.presentation != presentation || times.deadline != deadline) {
            throw new AssertionError(display + ": shown after " + times.presentation + ", needed after " + times.deadline);
        }
        if (times.deadline < times.interval * 3 / 4) {
            throw new AssertionError(display + " leaves no time to draw");
        }
    }

    public static void main(String[] arguments) {
        // Frames that start 2 ms after a refresh and are composed 6 ms after the next one: 3 ms are too few.
        expect("60 Hz", new FrameTimes(60, 2_000_000, 11_666_666), 31_333_332, 19_666_666);
        // Both at the refresh itself.
        expect("60 Hz without offsets", new FrameTimes(60, 0, 17_666_666), 33_333_332, 15_666_666);
        // Frames composed long before the refresh that shows them.
        expect("120 Hz", new FrameTimes(120, 1_000_000, 11_500_000), 23_999_999, 12_499_999);
        // Frames that start before the refresh.
        expect("90 Hz", new FrameTimes(90, -4_000_000, 9_000_000), 26_222_222, 17_222_222);
        System.out.println("Frame times tests passed");
    }
}
