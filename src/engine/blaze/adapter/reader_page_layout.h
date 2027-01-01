#pragma once
class LVDocView;
class ldomNode;

namespace kobalt {
void markChapterLeadingImages(LVDocView *view);
// The image that is the only content of the spine item around `node`, or null.
ldomNode *onlyImage(ldomNode *node);
// KindleComicConverter gives pages with black edges a black background.
bool blackPage(ldomNode *image);
} // namespace kobalt
