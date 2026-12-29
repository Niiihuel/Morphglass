//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

package io.github.niiihuel.morphglass;

// When a frame is shown, for the systems that do not say it, which are those before Android 13. Worked out from what the
// display tells of its own times (`Display`), all in nanoseconds.
final class FrameTimes {
    // From one refresh to the next.
    final long interval;
    // How long after the start of a frame the refresh that shows it comes, and the system needs the frame for it.
    final long presentation;
    final long deadline;

    FrameTimes(float refreshRate, long appVsyncOffset, long presentationDeadline) {
        interval = (long) (1e9 / refreshRate);
        // The start comes `appVsyncOffset` after a refresh. Of the next ones it is the first that leaves most of an
        // interval to draw: with less, whether a frame arrives for it would depend on what each one takes.
        final long needed = interval * 3 / 4 + appVsyncOffset + presentationDeadline;
        presentation = Math.max(1, Math.floorDiv(needed + interval - 1, interval)) * interval - appVsyncOffset;
        deadline = presentation - presentationDeadline;
    }
}
