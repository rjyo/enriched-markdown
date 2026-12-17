#pragma once

#import "ENRMUIKit.h"
#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

/// One row of the menu a long-pressed link opens (`linkMenuItems`).
@interface ENRMLinkMenuItem : NSObject
@property (nonatomic, copy) NSString *identifier;
@property (nonatomic, copy) NSString *title;
/// An asset-catalog image name, else an SF Symbol name; nil for none.
@property (nonatomic, copy, nullable) NSString *icon;
/// The row shows only for links whose URL is one of these; nil shows it for every link.
@property (nonatomic, copy, nullable) NSSet<NSString *> *urls;
@end

typedef void (^ENRMLinkMenuPressHandler)(NSString *url, NSString *itemId);

#ifdef __cplusplus
extern "C" {
#endif

#if !TARGET_OS_OSX
/// The menu for a long-pressed link: the items that apply to `url`, titled with
/// it. Nil when none applies (no items, or every one is limited to other URLs).
UIMenu *_Nullable ENRMBuildLinkMenu(NSArray<ENRMLinkMenuItem *> *_Nullable items, NSString *url,
                                    ENRMLinkMenuPressHandler handler);
#endif

#ifdef __cplusplus
}
#endif

NS_ASSUME_NONNULL_END

#ifdef __cplusplus
#include <vector>

template <typename T> static NSArray<ENRMLinkMenuItem *> *_Nullable ENRMLinkMenuItemsFromProps(const std::vector<T> &items)
{
  if (items.empty())
    return nil;
  NSMutableArray<ENRMLinkMenuItem *> *result = [NSMutableArray arrayWithCapacity:items.size()];
  for (const auto &item : items) {
    ENRMLinkMenuItem *entry = [ENRMLinkMenuItem new];
    entry.identifier = @(item.id.c_str());
    entry.title = @(item.title.c_str());
    NSString *icon = @(item.icon.c_str());
    entry.icon = icon.length > 0 ? icon : nil;
    if (!item.urls.empty()) {
      NSMutableSet<NSString *> *urls = [NSMutableSet setWithCapacity:item.urls.size()];
      for (const auto &url : item.urls)
        [urls addObject:@(url.c_str())];
      entry.urls = urls;
    }
    [result addObject:entry];
  }
  return result.count > 0 ? [result copy] : nil;
}

template <typename T>
static bool ENRMLinkMenuItemsChanged(const std::vector<T> &oldItems, const std::vector<T> &newItems)
{
  if (newItems.size() != oldItems.size())
    return true;
  for (size_t i = 0; i < newItems.size(); i++) {
    const auto &a = oldItems[i];
    const auto &b = newItems[i];
    if (a.id != b.id || a.title != b.title || a.icon != b.icon || a.urls != b.urls)
      return true;
  }
  return false;
}
#endif
