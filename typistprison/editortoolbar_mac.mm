#import <AppKit/NSAccessibility.h>
#import <AppKit/NSWorkspace.h>

bool macPrefersReducedMotion()
{
    return [[NSWorkspace sharedWorkspace] accessibilityDisplayShouldReduceMotion];
}
