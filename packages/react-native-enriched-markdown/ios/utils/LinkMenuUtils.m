#import "LinkMenuUtils.h"

@implementation ENRMLinkMenuItem
@end

#if !TARGET_OS_OSX
UIMenu *ENRMBuildLinkMenu(NSArray<ENRMLinkMenuItem *> *items, NSString *url, ENRMLinkMenuPressHandler handler)
{
  if (items.count == 0 || url.length == 0)
    return nil;
  NSMutableArray<UIMenuElement *> *actions = [NSMutableArray arrayWithCapacity:items.count];
  for (ENRMLinkMenuItem *item in items) {
    if (item.urls && ![item.urls containsObject:url])
      continue;
    NSString *itemId = item.identifier;
    // The app's own image first (drawn as a template, so the menu tints it
    // like its system icons), else an SF Symbol of that name.
    UIImage *image = item.icon ? ([[UIImage imageNamed:item.icon] imageWithRenderingMode:UIImageRenderingModeAlwaysTemplate]
                                     ?: [UIImage systemImageNamed:item.icon])
                               : nil;
    [actions addObject:[UIAction actionWithTitle:item.title
                                           image:image
                                      identifier:nil
                                         handler:^(__kindof UIAction *action) { handler(url, itemId); }]];
  }
  if (actions.count == 0)
    return nil;
  return [UIMenu menuWithTitle:url children:actions];
}
#endif
