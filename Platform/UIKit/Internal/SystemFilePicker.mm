//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Platform/UIKit/Internal/SystemFilePicker.h"
#include "Source/Application/Internal/LocalFile.h"
#import <PhotosUI/PhotosUI.h>
#import <UIKit/UIKit.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>
#import <objc/runtime.h>
#include <utility>

namespace {
// Where a file of this name can be for a while, alone in its folder.
NSURL *temporaryURL(NSString *name) {
    NSURL *folder =
        [NSFileManager.defaultManager.temporaryDirectory URLByAppendingPathComponent:NSUUID.UUID.UUIDString
                                                                         isDirectory:YES];
    [NSFileManager.defaultManager createDirectoryAtURL:folder
                           withIntermediateDirectories:YES
                                            attributes:nil
                                                 error:nil];
    return [folder URLByAppendingPathComponent:name isDirectory:NO];
}

UIViewController *presenter() {
    UIWindow *window = nil;
    for (UIScene *scene in UIApplication.sharedApplication.connectedScenes) {
        if ([scene isKindOfClass:UIWindowScene.class]) {
            UIWindow *key = static_cast<UIWindowScene *>(scene).keyWindow;
            if (key && (!window || scene.activationState == UISceneActivationStateForegroundActive)) {
                window = key;
            }
        }
    }
    UIViewController *controller = window.rootViewController;
    while (controller.presentedViewController && !controller.presentedViewController.isBeingDismissed) {
        controller = controller.presentedViewController;
    }
    return controller;
}
} // namespace

// Hears what the person chooses, once, and lives as long as the picker it was given to.
@interface MorphglassPickerDelegate : NSObject <
                                          UIDocumentPickerDelegate,
                                          PHPickerViewControllerDelegate,
                                          UIAdaptivePresentationControllerDelegate>
@end

@implementation MorphglassPickerDelegate {
    std::function<void(NSArray<NSURL *> *)> _completion;
}

+ (void)present:(UIViewController *)picker completion:(std::function<void(NSArray<NSURL *> *)>)completion {
    UIViewController *controller = presenter();
    if (!controller) {
        completion(@[]);
        return;
    }
    MorphglassPickerDelegate *delegate = [[MorphglassPickerDelegate alloc] init];
    delegate->_completion = std::move(completion);
    objc_setAssociatedObject(picker, @selector(present:completion:), delegate, OBJC_ASSOCIATION_RETAIN);
    [static_cast<id>(picker) setDelegate:delegate];
    // The photo library says nothing when it is dragged away.
    picker.presentationController.delegate = delegate;
    [controller presentViewController:picker animated:YES completion:nil];
}

- (void)finish:(NSArray<NSURL *> *)files {
    if (const auto completion = std::exchange(_completion, {})) {
        completion(files);
    }
}

- (void)documentPicker:(UIDocumentPickerViewController *)picker
    didPickDocumentsAtURLs:(NSArray<NSURL *> *)urls {
    [self finish:urls];
}

- (void)documentPickerWasCancelled:(UIDocumentPickerViewController *)picker {
    [self finish:@[]];
}

- (void)presentationControllerDidDismiss:(UIPresentationController *)controller {
    [self finish:@[]];
}

- (void)picker:(PHPickerViewController *)picker didFinishPicking:(NSArray<PHPickerResult *> *)results {
    [picker dismissViewControllerAnimated:YES completion:nil];
    NSMutableDictionary<NSNumber *, NSURL *> *files = [NSMutableDictionary dictionary];
    dispatch_group_t group = dispatch_group_create();
    [results enumerateObjectsUsingBlock:^(PHPickerResult *result, NSUInteger index, BOOL *) {
      dispatch_group_enter(group);
      // It may come from iCloud. The system deletes its file when this returns.
      [result.itemProvider loadFileRepresentationForTypeIdentifier:UTTypeImage.identifier
                                                 completionHandler:^(NSURL *url, NSError *) {
                                                   NSURL *copy =
                                                       url ? temporaryURL(url.lastPathComponent) : nil;
                                                   const bool copied = copy && [NSFileManager.defaultManager
                                                                                   copyItemAtURL:url
                                                                                           toURL:copy
                                                                                           error:nil];
                                                   dispatch_async(dispatch_get_main_queue(), ^{
                                                     if (copied) {
                                                         files[@(index)] = copy;
                                                     }
                                                     dispatch_group_leave(group);
                                                   });
                                                 }];
    }];
    dispatch_group_notify(group, dispatch_get_main_queue(), ^{
      NSArray<NSNumber *> *order = [files.allKeys sortedArrayUsingSelector:@selector(compare:)];
      [self finish:[files objectsForKeys:order notFoundMarker:static_cast<id>(NSNull.null)]];
    });
}

@end

namespace morphglass::detail {
namespace {
void open(const FilePicker::Options &options, FilePicker::OpenCompletion completion) {
    UIViewController *picker = nil;
    if (options.content == FilePicker::Content::Images) {
        PHPickerConfiguration *configuration = [[PHPickerConfiguration alloc] init];
        configuration.filter = PHPickerFilter.imagesFilter;
        configuration.selectionLimit = options.allowsMultipleSelection ? 0 : 1;
        picker = [[PHPickerViewController alloc] initWithConfiguration:configuration];
    } else {
        NSMutableArray<UTType *> *types = [NSMutableArray array];
        for (const auto &extension : options.extensions) {
            if (UTType *type = [UTType typeWithFilenameExtension:@(extension.c_str()) ?: @""]) {
                [types addObject:type];
            }
        }
        UIDocumentPickerViewController *documents = [[UIDocumentPickerViewController alloc]
            initForOpeningContentTypes:types.count ? types : @[ UTTypeItem ]
                                asCopy:YES];
        documents.allowsMultipleSelection = options.allowsMultipleSelection;
        picker = documents;
    }
    [MorphglassPickerDelegate present:picker
                           completion:[completion = std::move(completion)](NSArray<NSURL *> *urls) {
                               std::vector<PickedFile> files;
                               for (NSURL *url in urls) {
                                   files.push_back(localFile(url.fileSystemRepresentation));
                               }
                               completion(std::move(files));
                           }];
}

void save(
    const std::string &name, const std::vector<uint8_t> &contents, FilePicker::SaveCompletion completion
) {
    NSString *last = (@(name.c_str()) ?: @"").lastPathComponent;
    NSURL *file = temporaryURL(last.length ? last : @"File");
    if (!writeLocalFile(file.fileSystemRepresentation, contents)) {
        completion(false);
        return;
    }
    [MorphglassPickerDelegate
           present:[[UIDocumentPickerViewController alloc] initForExportingURLs:@[ file ] asCopy:YES]
        completion:[file, completion = std::move(completion)](NSArray<NSURL *> *urls) {
            [NSFileManager.defaultManager removeItemAtURL:file.URLByDeletingLastPathComponent error:nil];
            completion(urls.count > 0);
        }];
}
} // namespace

void connectFilePicker() {
    FilePicker::setSystem(open, save);
}
} // namespace morphglass::detail
