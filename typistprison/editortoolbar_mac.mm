#import <AppKit/NSCursor.h>
#import <AppKit/NSAccessibility.h>
#import <AppKit/NSWorkspace.h>

bool macPrefersReducedMotion()
{
    return [[NSWorkspace sharedWorkspace] accessibilityDisplayShouldReduceMotion];
}

void macRestoreEditorPointer()
{
    [NSCursor setHiddenUntilMouseMoves:NO];
    [[NSCursor IBeamCursor] set];
}
