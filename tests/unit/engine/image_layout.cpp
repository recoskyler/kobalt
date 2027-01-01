#include "check.h"
#include "epub_fixture.h"
#include "reader_inputs.h"
#include "engine/blaze/adapter/engine_document.h"
#include "render/page_content.h"
#include <QBuffer>
#include <QGuiApplication>
#include <QJsonObject>
#include <QTemporaryDir>
#include <cstdio>

using namespace kobalt;

// Pages that hold nothing but an image cover the whole screen in fixed-layout
// books, such as KindleComicConverter output. Pages with text in the same book
// keep the reader's margins, header and footer.
namespace {
constexpr int margin = 60, strips = 90;

bool red(QRgb pixel)
{
    return qRed(pixel) > 200 && qGreen(pixel) < 60 && qBlue(pixel) < 60;
}

template <typename Match>
QRect bounds(const QImage &image, Match match)
{
    QRect result;
    for (int y = 0; y < image.height(); ++y)
        for (int x = 0; x < image.width(); ++x)
            if (match(image.pixel(x, y)))
                result |= QRect(x, y, 1, 1);
    return result;
}

QByteArray png(QSize size)
{
    QImage art(size, QImage::Format_RGB32);
    art.fill(Qt::red);
    QByteArray bytes;
    QBuffer output(&bytes);
    require(output.open(QIODevice::WriteOnly) && art.save(&output, "PNG"), "Encode page image");
    return bytes;
}

QByteArray xhtml(const QByteArray &body, const QByteArray &style = {})
{
    return "<html xmlns='http://www.w3.org/1999/xhtml'><head><title>Page</title></head><body style=\""
            + style + "\">\n" + body + "\n</body></html>";
}

const QByteArray kindle = "<meta name='fixed-layout' content='true'/>";
const QByteArray comic = "<meta name='book-type' content='comic'/>";
const QByteArray kobo = "<meta property='rendition:layout'>pre-paginated</meta>";

// The pages in `order`: 'i' for an image page, 't' for text. The image pages use KindleComicConverter's markup.
test::BookFiles book(QSize image, const QByteArray &metadata, const QByteArray &bodyStyle = {},
                     const QByteArray &order = "iti")
{
    test::EpubPackage package;
    package.version = "3.0";
    package.metadata = metadata;
    const auto page = [&](const QByteArray &file) {
        return xhtml("<div style=\"text-align:center;\">\n<img width=\""
                             + QByteArray::number(image.width()) + "\" height=\""
                             + QByteArray::number(image.height()) + "\" src=\"" + file
                             + "\"/>\n</div>",
                     bodyStyle);
    };
    test::BookFiles files{ { "a.png", png(image) } };
    for (int index = 0; index < order.size(); ++index) {
        const auto name = QString("p%1.xhtml").arg(index + 1);
        package.spine << name;
        files[name] = order[index] == 'i'
                ? page("a.png")
                : xhtml("<p>Afterword. " + QByteArray("Words here. ").repeated(20) + "</p>");
    }
    return test::epub(files, package);
}

std::unique_ptr<EngineDocument> open(const test::BookFiles &data, QSize viewport,
                                     const QString &mode, bool dark = false,
                                     const QString &cache = {})
{
    auto model = std::make_unique<EngineDocument>(test::readerFonts());
    if (!cache.isEmpty())
        model->setDocumentCache(cache, "image-layout", "image-layout", 1024 * 1024);
    QString error;
    require(model->openResources(test::memoryResources(data), test::resourceSizes(data), viewport,
                                 { { "font_pixels", 24 },
                                   { "margin_pixels", margin },
                                   { "top_margin_pixels", margin },
                                   { "bottom_margin_pixels", margin },
                                   { "normalize_page_margins", true },
                                   { "normalize_text_colors", true },
                                   { "dark_mode", dark },
                                   { "image_layout", mode } },
                                 &error),
            qPrintable(error));
    return model;
}

QImage page(EngineDocument &model, int index)
{
    require(model.go(index), "Go to page");
    return model.image(index);
}

// The text page is the same as in any other book.
void requireText(EngineDocument &model, QSize viewport, const char *message)
{
    const auto text = page(model, 1);
    const auto paper = text.pixel(0, 0);
    const auto ink = bounds(text, [&](QRgb pixel) { return pixel != paper; });
    require(text.size() == viewport && !pageFullScreen(text) && pageViewport(text) == viewport
                    && !ink.isEmpty() && ink.left() >= margin - 4 && ink.top() >= margin - 4
                    && ink.right() <= viewport.width() - margin + 4,
            message);
}

void requireFull(EngineDocument &model, QSize viewport, const char *message,
                 QRect expected = QRect())
{
    const QSize screen = viewport + QSize(0, strips);
    if (expected.isNull())
        expected = QRect(QPoint(0, 0), screen);
    require(model.pages() == 3, "The image pages changed the page count");
    for (const int index : { 0, 2 }) {
        const auto image = page(model, index);
        const auto shown = bounds(image, red);
        if (image.size() != screen || shown != expected)
            std::fprintf(stderr, "page %d: %dx%d shows %d,%d %dx%d\n", index, image.width(),
                         image.height(), shown.x(), shown.y(), shown.width(), shown.height());
        require(image.size() == screen && shown == expected && pageFullScreen(image)
                        && pageViewport(image) == viewport,
                message);
    }
    requireText(model, viewport, "A text page between images lost its margins");
}

void requireRegular(EngineDocument &model, QSize viewport, const char *message)
{
    for (const int index : { 0, 2 }) {
        const auto image = page(model, index);
        const auto shown = bounds(image, red);
        require(image.size() == viewport && !pageFullScreen(image) && shown.left() >= margin
                        && shown.top() >= margin,
                message);
    }
    requireText(model, viewport, message);
}
} // namespace

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    const int originalPpi = readingPpi.load();
    readingStripHeight.store(strips);
    for (const int ppi : { 96, 300 }) {
        readingPpi.store(ppi);
        const QSize viewport = ppi == 96 ? QSize(600, 710) : QSize(1264, 1590);
        const QSize screen = viewport + QSize(0, strips);
        for (const auto &metadata : { kindle, comic, kobo }) {
            auto model = open(book(screen, metadata), viewport, "auto");
            requireFull(*model, viewport, "A fixed-layout page does not fill the screen");
            const auto state = model->settingsState();
            require(state.value("fixed_layout").toBool()
                            && state.value("margin_pixels").toInt() == margin
                            && state.value("top_margin_pixels").toInt() == margin,
                    "Full-page images changed the reported margins");
            // A hold opens the image, also where the footer would be.
            require(page(*model, 0).size() == screen
                            && model->imageAt({ 5, screen.height() - 2 }).size() == screen,
                    "A full-page image does not open from its bottom edge");
        }
        const auto kcc = book(screen, kobo), regular = book(screen, {});
        {
            auto model = open(regular, viewport, "auto");
            require(!model->settingsState().value("fixed_layout").toBool(),
                    "A regular book was detected as fixed-layout");
            requireRegular(*model, viewport, "A regular book changed");
            // The choice applies to the open book, in both directions.
            const auto choose = [&](const char *mode) {
                require(model->applyAppearance(
                                appearance::Patch(QJsonObject{ { "image_layout", mode } })),
                        "Change the image layout");
            };
            choose("on");
            requireFull(*model, viewport, "On does not fill the screen");
            choose("off");
            requireRegular(*model, viewport, "Off did not restore the page");
        }
        requireRegular(*open(kcc, viewport, "off"), viewport, "Off kept full-page images");
        requireFull(*open(kcc, viewport, "auto", true), viewport, "Dark mode changed the image");
        requireFull(*open(book(screen / 2, kobo), viewport, "auto"), viewport,
                    "A small image does not grow to the screen");
        {
            // A settings preview of a short last page fills the screen from
            // earlier pages. It shows the text, not just the image before it.
            auto model = open(book(screen, kobo, {}, "it"), viewport, "auto");
            require(model->pages() == 2 && model->go(1), "Go to the last text page");
            for (const bool stayInChapter : { true, false }) {
                const auto preview = model->imageFromAnchor(stayInChapter);
                require(preview.size() == viewport && !pageFullScreen(preview),
                        "The preview of a text page became a full-page image");
            }
            require(model->go(0) && pageFullScreen(model->imageFromAnchor(true)),
                    "The preview of an image page is not full screen");
            auto last = open(book(screen, kobo, {}, "ti"), viewport, "auto");
            require(last->go(1) && pageFullScreen(last->imageFromAnchor(true)),
                    "The preview of a last image page is not full screen");
        }
        {
            QTemporaryDir cache;
            require(cache.isValid(), "Create cache");
            require(open(kcc, viewport, "auto", false, cache.path())->saveDocumentCache(),
                    "Save the comic's cache");
            requireFull(*open(kcc, viewport, "auto", false, cache.path()), viewport,
                        "A cached comic does not fill the screen");
        }
        {
            // Another shape keeps its proportions, on the page's own background.
            const QSize narrow(screen.width() / 2, screen.height());
            const QRect middle(QPoint(screen.width() / 4, 0), narrow);
            auto white = open(book(narrow, kobo), viewport, "auto");
            requireFull(*white, viewport, "A narrow image is not centered", middle);
            require(page(*white, 0).pixel(0, 0) == qRgb(255, 255, 255), "White page is not white");
            auto black = open(book(narrow, kobo, "background-color:#000000;"), viewport, "auto");
            requireFull(*black, viewport, "A black page moved its image", middle);
            require(page(*black, 0).pixel(0, 0) == qRgb(0, 0, 0), "Black page has white edges");
        }
    }
    readingPpi.store(originalPpi);
    std::puts("PASS: image-only pages fill the screen and text pages keep their margins");
}
