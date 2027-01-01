#include "app/reader_interface.h"
#include "app/reader_window.h"
#include "app/reader/views/reading_page.h"
#include "app/reader/window/opening.h"
#include "ui/style/fonts.h"
#include "reading/header_footer.h"
#include "support/reading_density.h"

namespace kobalt {
namespace {
QSize readingViewport(QSize screen, const QJsonObject &preferences)
{
    const int strips = stripHeight(
            headerfooter::select(preferences, isPhoneScreen(screen, ui::density())).layout);
    // The first page can be a full-page image, before the reader window exists.
    readingStripHeight.store(strips);
    screen.rheight() -= strips;
    return screen;
}
} // namespace

const ReaderInterface &readerInterface()
{
    static const ReaderInterface implementation{
        createReaderWindow,
        [](QWidget *background, const QJsonObject &preferences,
           PresentationFactory presentation) -> std::unique_ptr<ReaderOpeningView> {
            // The opening screen uses the first fonts, so choose their weight here.
            ui::setInterfaceWeight(ui::heavierTextSteps);
            return createOpening(background, preferences, std::move(presentation));
        },
        createOpeningSurface,
        readingViewport,
        ui::setDensity,
        ui::setLargeText
    };
    return implementation;
}
} // namespace kobalt
