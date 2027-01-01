#include "app/reader/views/reading_page.h"
#include "support/epub_fixture.h"
#include "reading/header_footer.h"
#include "render/page_content.h"
#include "suite.h"

#include "fixture.h"

using namespace desktop_tests;

namespace {
bool redPixel(const QImage &image, QPoint point)
{
    const auto color = image.pixelColor(point);
    return color.red() > 200 && color.green() < 60 && color.blue() < 60;
}

// Cover, text, two images, text. The images have the proportions of the page widget.
test::BookFiles comicBook(QSize shape, const QByteArray &metadata)
{
    QImage art(shape, QImage::Format_RGB32);
    art.fill(Qt::red);
    QByteArray png;
    QBuffer output(&png);
    if (!output.open(QIODevice::WriteOnly) || !art.save(&output, "PNG"))
        return {};
    test::EpubPackage package("Comic", "en");
    package.version = "3.0";
    package.metadata = metadata;
    const auto xhtml = [](const QByteArray &body) {
        return "<html xmlns='http://www.w3.org/1999/xhtml'><head><title>Page</title></head><body>"
                + body + "</body></html>";
    };
    test::BookFiles files;
    for (int index = 1; index <= 5; ++index) {
        const auto number = QByteArray::number(index);
        const auto name = QString("p%1.xhtml").arg(index);
        package.spine << name;
        if (index == 2 || index == 5) {
            files[name] =
                    xhtml("<p>" + QByteArray("Words between the images. ").repeated(12) + "</p>");
            continue;
        }
        files[QString("p%1.png").arg(index)] = png;
        files[name] =
                xhtml("<div style='text-align:center;'><img width='"
                      + QByteArray::number(shape.width()) + "' height='"
                      + QByteArray::number(shape.height()) + "' src='p" + number + ".png'/></div>");
    }
    return test::epub(files, package);
}
} // namespace

// Checks that image-only pages of a comic cover the whole page and that text pages get their header, footer and margins back.
void DesktopTests::fullPageImages_data()
{
    QTest::addColumn<bool>("dark");
    QTest::newRow("light") << false;
    QTest::newRow("dark") << true;
}

void DesktopTests::fullPageImages()
{
    QFETCH(bool, dark);
    Fixture fixture(dark);
    QVERIFY(fixture.prepared);
    QSignalSpy opened(&fixture.window, &desktop::Window::bookOpened);
    fixture.window.openBook(book);
    QTRY_COMPARE_WITH_TIMEOUT(opened.count(), 1, 30000);
    QTRY_VERIFY(!fixture.state().value("busy").toBool());
    auto *page = static_cast<ReadingPage *>(fixture.widget("readingPage"));
    QVERIFY(page && !page->fullScreen());
    const int top = page->topHeight(), bottom = page->bottomHeight();
    const QSize screen = page->size();
    QVERIFY(top + bottom > 0);
    fixture.window.readerWindow()->close();
    QTRY_VERIFY(fixture.window.idle());
    const auto before = storage::readJson(fixture.paths.preferences());

    const auto requireFull = [&] {
        page = static_cast<ReadingPage *>(fixture.widget("readingPage"));
        QTRY_VERIFY(page->fullScreen());
        QCOMPARE(page->topHeight(), 0);
        QCOMPARE(page->bottomHeight(), 0);
        QTRY_COMPARE(page->image.size(), page->size());
        // The painted widget, not only its image: no strip, margin or gap on any edge.
        QTRY_VERIFY(redPixel(page->grab().toImage(), { 0, 0 }));
        const auto shown = page->grab().toImage();
        const int right = shown.width() - 1, last = shown.height() - 1;
        for (const QPoint point : { QPoint(0, 0), QPoint(right, 0), QPoint(0, last),
                                    QPoint(right, last), QPoint(right / 2, last / 2) })
            QVERIFY2(redPixel(shown, point),
                     qPrintable(QString("%1,%2").arg(point.x()).arg(point.y())));
    };
    const auto requireText = [&] {
        page = static_cast<ReadingPage *>(fixture.widget("readingPage"));
        QTRY_VERIFY(!page->fullScreen());
        QCOMPARE(page->topHeight(), top);
        QCOMPARE(page->bottomHeight(), bottom);
        QCOMPARE(page->image.size(), page->size() - QSize(0, top + bottom));
        const auto shown = page->grab().toImage();
        for (const QPoint point : { QPoint(0, 0), QPoint(shown.width() - 1, shown.height() - 1) })
            QVERIFY(!redPixel(shown, point));
    };
    const auto openComic = [&](const QString &name, const QByteArray &metadata) {
        const int count = opened.count();
        QVERIFY(writeBook(fixture.directory.path(), name, comicBook(screen, metadata)));
        fixture.window.openBook(fixture.directory.filePath(name));
        QTRY_COMPARE_WITH_TIMEOUT(opened.count(), count + 1, 30000);
        QTRY_VERIFY(!fixture.state().value("busy").toBool());
    };
    const auto closeReader = [&] {
        fixture.window.readerWindow()->close();
        QTRY_VERIFY(fixture.window.idle());
    };

    openComic("comic.epub", "<meta property='rendition:layout'>pre-paginated</meta>");
    // Forward and back, over every kind of boundary.
    for (const int direction : { 1, -1 }) {
        for (int step = 0; step < 5; ++step) {
            const int index = direction > 0 ? step : 4 - step;
            if (index == 1 || index == 4)
                requireText();
            else
                requireFull();
            if (QTest::currentTestFailed())
                return;
            if (step < 4)
                QVERIFY(fixture.turnPage(direction));
        }
    }
    // The bars still open over a full-page image.
    QVERIFY(fixture.press("readingPage"));
    QTRY_VERIFY(fixture.visible("readingMenuControlsTop"));
    QVERIFY(fixture.press("readingPage"));
    QTRY_VERIFY(fixture.readingReady());
    requireFull();
    closeReader();

    // The comic wrote nothing to the layout of other books.
    const auto after = storage::readJson(fixture.paths.preferences());
    for (const auto *key : { headerfooter::presetKey, headerfooter::textKey, "page_margins" })
        QCOMPARE(after.value(key), before.value(key));

    // The same images in a regular book stay inside its layout, until the reader turns them on.
    openComic("regular.epub", {});
    requireText();
    QVERIFY(fixture.press("readingPage"));
    QVERIFY(fixture.press("navigationLayout"));
    QTRY_VERIFY(fixture.visible("appearanceImageLayout_on"));
    QVERIFY(fixture.press("appearanceImageLayout_on"));
    QTRY_VERIFY(!fixture.state().value("appearance_applying").toBool(true));
    if (fixture.visible("readingMenuControlsTop"))
        QVERIFY(fixture.press("readingPage"));
    QTRY_VERIFY(fixture.readingReady());
    requireFull();
    QVERIFY(fixture.turnPage(1));
    requireText();
}
