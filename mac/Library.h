#pragma once
#import <AVFoundation/AVFoundation.h>
#import "Audio.h"

namespace snow {
inline NSArray<NSURL *> *songs(NSURL *folder) {
    if (!folder.isFileURL) return @[];
    NSArray *entries = [NSFileManager.defaultManager contentsOfDirectoryAtURL:folder
        includingPropertiesForKeys:@[NSURLIsRegularFileKey]
        options:NSDirectoryEnumerationSkipsHiddenFiles error:nil];
    NSMutableArray<NSURL *> *files = [NSMutableArray array];
    NSArray *formats = @[@"mp3",@"m4a",@"wav",@"aiff",@"aif",@"aac"];
    for (NSURL *url in entries) {
        if (![formats containsObject:url.pathExtension.lowercaseString]) continue;
        NSNumber *regular = nil;
        if ([url getResourceValue:&regular forKey:NSURLIsRegularFileKey error:nil] && regular.boolValue)
            [files addObject:url];
    }
    [files sortUsingComparator:^NSComparisonResult(NSURL *a, NSURL *b) {
        return [a.lastPathComponent compare:b.lastPathComponent options:NSLiteralSearch];
    }];
    return files;
}

inline float musicGain(double position, double voiceSeconds) {
    double elapsed = position-2;
    float duck = voiceSeconds > 0 ? 1.f-.82f*fade((elapsed+.5)*2)*fade((voiceSeconds+.65-elapsed)/.65) : 1.f;
    return .70f*fade(position)*fade((duration-position)/1.9)*duck;
}
}
