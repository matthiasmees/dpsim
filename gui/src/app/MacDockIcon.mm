#import <AppKit/AppKit.h>

#include "MacDockIcon.h"

void setMacDockIcon() {
  @autoreleasepool {
    [NSApplication sharedApplication];
    NSString *bundlePath = [[NSBundle mainBundle] bundlePath];
    NSImage *icon = [[NSWorkspace sharedWorkspace] iconForFile:bundlePath];
    if (icon) {
      // Use Launch Services' resolved app icon. Loading the 512-point ICNS
      // directly gives NSApplication a much larger logical image than the
      // 32-point icon used for the pinned Dock tile.
      [NSApp setApplicationIconImage:icon];
    }
  }
}
