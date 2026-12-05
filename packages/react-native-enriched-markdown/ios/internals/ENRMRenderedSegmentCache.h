#pragma once

#include "MeasurementCache.h"
#import "ENRMTextRenderer.h"
#import "ParagraphStyleUtils.h"
#import "RenderedMarkdownSegment.h"
#import <Foundation/Foundation.h>
#include <list>
#include <mutex>
#include <string>
#include <tuple>
#include <unordered_map>

namespace facebook::react {

/**
 * Full render-style fingerprint: extends computeStyleFingerprint (layout metrics)
 * with visual-only properties (colors, underlines, syntax colors, link variants)
 * so cached attributed segments are invalidated on theme/color changes too.
 */
template <typename StyleStruct> inline size_t computeRenderStyleFingerprint(const StyleStruct &s)
{
  size_t h = computeStyleFingerprint(s);
  auto hashFields = [&](auto... args) { (HashUtils::hash_one(h, args), ...); };

  hashFields(s.paragraph.color, s.h1.color, s.h2.color, s.h3.color, s.h4.color, s.h5.color, s.h6.color);
  hashFields(s.blockquote.color, s.blockquote.borderColor, s.blockquote.backgroundColor);
  hashFields(s.list.color, s.list.bulletColor, s.list.markerColor);
  hashFields(s.codeBlock.color, s.codeBlock.backgroundColor, s.codeBlock.borderColor);
  hashFields(s.codeBlock.syntaxColors.keyword, s.codeBlock.syntaxColors.operatorColor,
             s.codeBlock.syntaxColors.punctuation, s.codeBlock.syntaxColors.string, s.codeBlock.syntaxColors.number,
             s.codeBlock.syntaxColors.constant, s.codeBlock.syntaxColors.comment, s.codeBlock.syntaxColors.function,
             s.codeBlock.syntaxColors.type, s.codeBlock.syntaxColors.variable, s.codeBlock.syntaxColors.property,
             s.codeBlock.syntaxColors.tag, s.codeBlock.syntaxColors.attribute, s.codeBlock.syntaxColors.embedded);
  hashFields(s.code.color, s.code.backgroundColor, s.code.borderColor);
  hashFields(s.link.color, s.link.underline, s.link.backgroundColor);
  for (const auto &variant : s.linkVariants) {
    hashFields(variant.pattern, variant.color, variant.underline, variant.backgroundColor);
  }
  hashFields(s.strong.color, s.em.color, s.strikethrough.color, s.underline.color);
  hashFields(s.thematicBreak.color);
  hashFields(s.table.color, s.table.headerBackgroundColor, s.table.headerTextColor, s.table.rowEvenBackgroundColor,
             s.table.rowOddBackgroundColor, s.table.borderColor);
  hashFields(s.math.color, s.math.backgroundColor, s.inlineMath.color);
  hashFields(s.taskList.checkedColor, s.taskList.borderColor, s.taskList.checkmarkColor, s.taskList.checkedTextColor,
             s.taskList.checkedStrikethrough);
  hashFields(s.spoiler.color);
  hashFields(s.superscript.fontScale, s.superscript.baselineOffsetScale, s.subscript.fontScale,
             s.subscript.baselineOffsetScale);
  return h;
}

struct RenderedSegmentCacheKey {
  std::string markdown;
  size_t renderStyleFingerprint;
  bool allowTrailingMargin;
  bool allowFontScaling;
  double maxFontSizeMultiplier;
  CGFloat fontScale;
  bool md4cFlagsUnderline;
  bool md4cFlagsSuperscript;
  bool md4cFlagsSubscript;
  bool md4cFlagsHighlight;
  bool md4cFlagsLatexMath;
  bool md4cFlagsHardSoftBreaks;
  NSUInteger lineBreakStrategy;
  NSInteger writingDirectionMode;
  NSInteger resolvedLayoutDirection;

  bool operator==(const RenderedSegmentCacheKey &other) const
  {
    return std::tie(markdown, renderStyleFingerprint, allowTrailingMargin, allowFontScaling, maxFontSizeMultiplier,
                    fontScale, md4cFlagsUnderline, md4cFlagsSuperscript, md4cFlagsSubscript, md4cFlagsHighlight,
                    md4cFlagsLatexMath, md4cFlagsHardSoftBreaks, lineBreakStrategy, writingDirectionMode,
                    resolvedLayoutDirection) ==
           std::tie(other.markdown, other.renderStyleFingerprint, other.allowTrailingMargin, other.allowFontScaling,
                    other.maxFontSizeMultiplier, other.fontScale, other.md4cFlagsUnderline, other.md4cFlagsSuperscript,
                    other.md4cFlagsSubscript, other.md4cFlagsHighlight, other.md4cFlagsLatexMath,
                    other.md4cFlagsHardSoftBreaks, other.lineBreakStrategy, other.writingDirectionMode,
                    other.resolvedLayoutDirection);
  }
};

struct RenderedSegmentCacheKeyHash {
  size_t operator()(const RenderedSegmentCacheKey &key) const
  {
    size_t h = 0;
    HashUtils::hash_one(h, key.markdown);
    HashUtils::hash_one(h, key.renderStyleFingerprint);
    HashUtils::hash_one(h, key.allowTrailingMargin);
    HashUtils::hash_one(h, key.allowFontScaling);
    HashUtils::hash_one(h, key.maxFontSizeMultiplier);
    HashUtils::hash_one(h, key.fontScale);
    HashUtils::hash_one(h, key.md4cFlagsUnderline);
    HashUtils::hash_one(h, key.md4cFlagsSuperscript);
    HashUtils::hash_one(h, key.md4cFlagsSubscript);
    HashUtils::hash_one(h, key.md4cFlagsHighlight);
    HashUtils::hash_one(h, key.md4cFlagsLatexMath);
    HashUtils::hash_one(h, key.md4cFlagsHardSoftBreaks);
    HashUtils::hash_one(h, key.lineBreakStrategy);
    HashUtils::hash_one(h, key.writingDirectionMode);
    HashUtils::hash_one(h, key.resolvedLayoutDirection);
    return h;
  }
};

/**
 * Returns YES when `segments` can safely be shared across views (no stateful
 * NSTextAttachment objects such as ENRMImageAttachment / inline math / thematic break).
 */
static inline BOOL ENRMSegmentsAreCacheable(NSArray<ENRMRenderedSegment *> *segments)
{
  if (!segments || segments.count == 0) {
    return NO;
  }
  for (ENRMRenderedSegment *segment in segments) {
    if (segment.kind == ENRMSegmentKindText && segment.textResult.attributedText.length > 0) {
      __block BOOL hasAttachment = NO;
      NSAttributedString *attr = segment.textResult.attributedText;
      [attr enumerateAttribute:NSAttachmentAttributeName
                       inRange:NSMakeRange(0, attr.length)
                       options:NSAttributedStringEnumerationLongestEffectiveRangeNotRequired
                    usingBlock:^(id value, NSRange range, BOOL *stop) {
                      if (value != nil) {
                        hasAttachment = YES;
                        *stop = YES;
                      }
                    }];
      if (hasAttachment) {
        return NO;
      }
    }
  }
  return YES;
}

/**
 * Thread-safe bounded LRU cache of parsed + attributed ENRMRenderedSegment arrays,
 * shared between view-free Fabric measurement (ENRMMeasureSegmentedMarkdownViewFree)
 * and EnrichedMarkdown view mounting (renderMarkdownContent:).
 */
class RenderedSegmentCache {
public:
  struct CacheEntry {
    RenderedSegmentCacheKey key;
    NSArray<ENRMRenderedSegment *> *segments;
  };

  static RenderedSegmentCache &shared()
  {
    static RenderedSegmentCache instance;
    return instance;
  }

  NSArray<ENRMRenderedSegment *> *_Nullable get(const RenderedSegmentCacheKey &key)
  {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = map_.find(key);
    if (it == map_.end()) {
      return nil;
    }
    list_.splice(list_.begin(), list_, it->second);
    return it->second->segments;
  }

  void set(const RenderedSegmentCacheKey &key, NSArray<ENRMRenderedSegment *> *segments)
  {
    if (!ENRMSegmentsAreCacheable(segments)) {
      return;
    }
    const size_t entryBytes = key.markdown.size();
    if (entryBytes > kMaxMarkdownBytes) {
      return;
    }

    std::lock_guard<std::mutex> lock(mutex_);
    auto it = map_.find(key);
    if (it != map_.end()) {
      it->second->segments = segments;
      list_.splice(list_.begin(), list_, it->second);
      return;
    }

    while (map_.size() >= kMaxEntries || totalMarkdownBytes_ + entryBytes > kMaxMarkdownBytes) {
      auto &lastEntry = list_.back();
      totalMarkdownBytes_ -= lastEntry.key.markdown.size();
      map_.erase(lastEntry.key);
      list_.pop_back();
    }

    list_.push_front({key, segments});
    map_.emplace(std::cref(list_.front().key), list_.begin());
    totalMarkdownBytes_ += entryBytes;
  }

private:
  RenderedSegmentCache() = default;

  static constexpr size_t kMaxEntries = 128;
  static constexpr size_t kMaxMarkdownBytes = 4 * 1024 * 1024;

  using KeyRef = std::reference_wrapper<const RenderedSegmentCacheKey>;
  struct KeyRefEqual {
    bool operator()(const RenderedSegmentCacheKey &a, const RenderedSegmentCacheKey &b) const
    {
      return a == b;
    }
  };

  size_t totalMarkdownBytes_ = 0;
  mutable std::mutex mutex_;
  std::list<CacheEntry> list_;
  std::unordered_map<KeyRef, std::list<CacheEntry>::iterator, RenderedSegmentCacheKeyHash, KeyRefEqual> map_;
};

} // namespace facebook::react
