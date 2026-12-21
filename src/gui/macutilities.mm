/*
 * Bittorrent Client using Qt and libtorrent.
 * Copyright (C) 2017  Brian Kendall <brian@briankendall.net>
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301, USA.
 *
 * In addition, as a special exception, the copyright holders give permission to
 * link this program with the OpenSSL project's "OpenSSL" library (or with
 * modified versions of it that use the same license as the "OpenSSL" library),
 * and distribute the linked executables. You must obey the GNU General Public
 * License in all respects for all of the code used other than "OpenSSL".  If you
 * modify file(s), you may extend this exception to your version of the file(s),
 * but you are not obligated to do so. If you do not wish to do so, delete this
 * exception statement from your version.
 */

#include "macutilities.h"

#import <Cocoa/Cocoa.h>
#import <Foundation/Foundation.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>
#import <UserNotifications/UserNotifications.h>
#include <objc/message.h>

#include <QColor>
#include <QCoreApplication>
#include <QMenu>
#include <QObject>
#include <QPixmap>
#include <QPointer>
#include <QSize>
#include <QString>
#include <QWidget>

#include "base/logger.h"
#include "base/path.h"

QImage qt_mac_toQImage(CGImageRef image);

namespace MacUtils
{
    QPixmap pixmapForExtension(const QString &ext, const QSize &size)
    {
        @autoreleasepool
        {
            const NSImage *image = [[NSWorkspace sharedWorkspace]
                iconForContentType:[UTType typeWithFilenameExtension:ext.toNSString()]];
            if (image)
            {
                NSRect rect = NSMakeRect(0, 0, size.width(), size.height());
                CGImageRef cgImage = [image CGImageForProposedRect:&rect context:nil hints:nil];
                return QPixmap::fromImage(qt_mac_toQImage(cgImage));
            }

            return QPixmap();
        }
    }

    void overrideDockClickHandler(bool (*dockClickHandler)(id, SEL, ...))
    {
        NSApplication *appInst = [NSApplication sharedApplication];

        if (!appInst)
            return;

        Class delClass = [[appInst delegate] class];
        SEL shouldHandle = sel_registerName("applicationShouldHandleReopen:hasVisibleWindows:");

        if (class_getInstanceMethod(delClass, shouldHandle))
        {
            if (class_replaceMethod(delClass, shouldHandle, reinterpret_cast<IMP>(dockClickHandler), "B@:"))
                qDebug("Registered dock click handler (replaced original method)");
            else
                qWarning("Failed to replace method for dock click handler");
        }
        else
        {
            if (class_addMethod(delClass, shouldHandle, reinterpret_cast<IMP>(dockClickHandler), "B@:"))
                qDebug("Registered dock click handler");
            else
                qWarning("Failed to register dock click handler");
        }
    }

    void askForNotificationPermission()
    {
        @autoreleasepool
        {
            [UNUserNotificationCenter.currentNotificationCenter requestAuthorizationWithOptions:
                    (UNAuthorizationOptionAlert + UNAuthorizationOptionSound)
                            completionHandler:^([[maybe_unused]] BOOL granted, NSError * _Nullable error)
                            {
                                if (error)
                                {
                                    LogMsg(QCoreApplication::translate("MacUtils", "Permission for notifications not granted. Error: \"%1\"").arg
                                                                               (QString::fromNSString(error.localizedDescription)), Log::WARNING);
                                }
                            }];
        }
    }

    void displayNotification(const QString &title, const QString &message)
    {
        @autoreleasepool
        {
            UNMutableNotificationContent *content = [[UNMutableNotificationContent alloc] init];
            content.title = title.toNSString();
            content.body = message.toNSString();
            content.sound = [UNNotificationSound defaultSound];
            UNNotificationRequest *request = [UNNotificationRequest requestWithIdentifier:
                                              [[NSUUID UUID] UUIDString] content:content
                                                                                trigger:nil];
            [UNUserNotificationCenter.currentNotificationCenter
                addNotificationRequest:request withCompletionHandler:nil];
        }
    }

    void openFiles(const PathList &pathList)
    {
        @autoreleasepool
        {
            NSMutableArray *pathURLs = [NSMutableArray arrayWithCapacity:pathList.size()];

            for (const auto &path : pathList)
                [pathURLs addObject:[NSURL fileURLWithPath:path.toString().toNSString()]];

            // In some unknown way, the next line affects Qt's main loop causing the crash
            // in QApplication::exec() on processing next event after this call.
            // Even crash doesn't happen exactly after this call, it will happen on
            // application exit. Call stack and disassembly are the same in all cases.
            // But running it in another thread (aka in background) solves the issue.
            dispatch_async(dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^
            {
                [[NSWorkspace sharedWorkspace] activateFileViewerSelectingURLs:pathURLs];
            });
        }
    }

    bool isMagnetLinkAssocSet()
    {
        @autoreleasepool
        {
            const NSURL *magnetStandardURL = [[NSWorkspace sharedWorkspace] URLForApplicationToOpenURL:[NSURL URLWithString:@"magnet:"]];
            const NSURL *qbtURL = [[NSBundle mainBundle] bundleURL];
            return [magnetStandardURL isEqual:qbtURL];
        }
    }

    void setMagnetLinkAssoc()
    {
        @autoreleasepool
        {
            [[NSWorkspace sharedWorkspace] setDefaultApplicationAtURL:[[NSBundle mainBundle] bundleURL]
                toOpenURLsWithScheme:@"magnet" completionHandler:nil];
        }
    }

    bool isTorrentFileAssocSet()
    {
        @autoreleasepool
        {
            const NSURL *torrentStandardURL = [[NSWorkspace sharedWorkspace]
                URLForApplicationToOpenContentType:[UTType typeWithFilenameExtension:@"torrent"]];
            const NSURL *qbtURL = [[NSBundle mainBundle] bundleURL];
            return [torrentStandardURL isEqual:qbtURL];
        }
    }

    void setTorrentFileAssoc()
    {
        @autoreleasepool
        {
            [[NSWorkspace sharedWorkspace] setDefaultApplicationAtURL:[[NSBundle mainBundle] bundleURL]
                toOpenContentType:[UTType typeWithFilenameExtension:@"torrent"]
                completionHandler:nil];
        }
    }

    QString badgeLabelText()
    {
        return QString::fromNSString(NSApp.dockTile.badgeLabel);
    }

    void setBadgeLabelText(const QString &text)
    {
        NSApp.dockTile.badgeLabel = text.toNSString();
    }

    void closeNativeWindow(const QWidget *widget)
    {
        auto *view = reinterpret_cast<NSView *>(widget->winId());
        [view.window close];
    }

    void setupFileMenu(QMenu *fileMenu)
    {
        Q_ASSERT(fileMenu);
        if (!fileMenu) [[unlikely]]
            return;

        @autoreleasepool
        {
            NSMenu *nsFileMenu = fileMenu->toNSMenu();
            if (!nsFileMenu)
            {
                qWarning("Failed to get NSMenu from QMenu for File menu setup");
                return;
            }

            NSMenuItem *closeWindowItem = [[[NSMenuItem alloc]
                initWithTitle:NSLocalizedStringFromTableInBundle(
                    @"Close Window",
                    @"MenuCommands",
                    [NSBundle bundleForClass:[NSApplication class]],
                    @"")
                action:@selector(performClose:)
                keyEquivalent:@"w"] autorelease];
            [nsFileMenu addItem:closeWindowItem];
        }
    }

    void setupWindowMenu(QMenu *windowMenu)
    {
        Q_ASSERT(windowMenu);
        if (!windowMenu) [[unlikely]]
            return;

        @autoreleasepool
        {
            NSMenu *nsWindowMenu = windowMenu->toNSMenu();

            if (!nsWindowMenu)
            {
                qWarning("Failed to get NSMenu from QMenu for Window menu setup");
                return;
            }

            [nsWindowMenu setTitle:NSLocalizedStringFromTableInBundle(
                              @"Window",
                              @"MenuCommands",
                              [NSBundle bundleForClass:[NSApplication class]],
                              @"")];

            NSMenuItem *minimizeItem = [[[NSMenuItem alloc]
                initWithTitle:NSLocalizedStringFromTableInBundle(
                    @"Minimize",
                    @"MenuCommands",
                    [NSBundle bundleForClass:[NSApplication class]],
                    @"")
                action:@selector(performMiniaturize:)
                keyEquivalent:@"m"] autorelease];
            [nsWindowMenu addItem:minimizeItem];

            NSMenuItem *zoomItem = [[[NSMenuItem alloc]
                initWithTitle:NSLocalizedStringFromTableInBundle(
                    @"Zoom",
                    @"MenuCommands",
                    [NSBundle bundleForClass:[NSApplication class]],
                    @"")
                action:@selector(performZoom:)
                keyEquivalent:@""] autorelease];
            [nsWindowMenu addItem:zoomItem];

            NSMenuItem *fullScreenItem = [[[NSMenuItem alloc]
                initWithTitle:NSLocalizedStringFromTableInBundle(
                    @"Enter Full Screen",
                    @"MenuCommands",
                    [NSBundle bundleForClass:[NSApplication class]],
                    @"")
                action:@selector(toggleFullScreen:)
                keyEquivalent:@"f"] autorelease];
            fullScreenItem.keyEquivalentModifierMask = (NSEventModifierFlagControl | NSEventModifierFlagCommand);
            [nsWindowMenu addItem:fullScreenItem];

            [nsWindowMenu addItem:[NSMenuItem separatorItem]];

            NSMenuItem *bringAllToFrontItem = [[[NSMenuItem alloc]
                initWithTitle:NSLocalizedStringFromTableInBundle(
                    @"Bring All to Front",
                    @"MenuCommands",
                    [NSBundle bundleForClass:[NSApplication class]],
                    @"")
                action:@selector(arrangeInFront:)
                keyEquivalent:@""] autorelease];
            [nsWindowMenu addItem:bringAllToFrontItem];

            // Set it as the Window menu for the application
            // macOS will automatically populate it with the remaining standard window operations
            [NSApp setWindowsMenu:nsWindowMenu];
        }
    }

    QColor systemAccentColor()
    {
        @autoreleasepool
        {
            if (@available(macOS 10.14, *))
            {
                NSColor *accent = [[NSColor controlAccentColor] colorUsingColorSpace:[NSColorSpace sRGBColorSpace]];
                if (accent)
                {
                    return QColor::fromRgbF(accent.redComponent, accent.greenComponent, accent.blueComponent, accent.alphaComponent);
                }
            }

            return QColor(0, 122, 255);
        }
    }

    bool isDarkAppearance()
    {
        @autoreleasepool
        {
            if (@available(macOS 10.14, *))
            {
                NSAppearance *appearance = [NSApp effectiveAppearance];
                NSAppearanceName match = [appearance bestMatchFromAppearancesWithNames:@[
                    NSAppearanceNameAqua,
                    NSAppearanceNameDarkAqua
                ]];
                return [match isEqualToString:NSAppearanceNameDarkAqua];
            }

            return false;
        }
    }

    void configureMainWindow(QWidget *window)
    {
        if (!window)
            return;

        @autoreleasepool
        {
            NSView *nsView = reinterpret_cast<NSView *>(window->winId());
            NSWindow *nsWindow = nsView ? [nsView window] : nil;
            if (!nsWindow)
                return;

            if (@available(macOS 11.0, *))
            {
                nsWindow.toolbarStyle = NSWindowToolbarStyleUnifiedCompact;
                nsWindow.titlebarSeparatorStyle = NSTitlebarSeparatorStyleLine;
            }
            if (@available(macOS 10.12, *))
                nsWindow.tabbingMode = NSWindowTabbingModeDisallowed;
        }
    }

    void configureDialogWindow(QWidget *dialog)
    {
        if (!dialog)
            return;

        @autoreleasepool
        {
            NSView *nsView = reinterpret_cast<NSView *>(dialog->winId());
            NSWindow *nsWindow = nsView ? [nsView window] : nil;
            if (!nsWindow)
                return;

            if (@available(macOS 11.0, *))
                nsWindow.titlebarSeparatorStyle = NSTitlebarSeparatorStyleLine;
            if (@available(macOS 10.12, *))
                nsWindow.tabbingMode = NSWindowTabbingModeDisallowed;
        }
    }

    void applySidebarVibrancy(QWidget *sidebar, QWidget *contentWidget)
    {
        if (!sidebar)
            return;

        sidebar->setAttribute(Qt::WA_TranslucentBackground, true);
        sidebar->setAutoFillBackground(false);
        if (contentWidget)
        {
            contentWidget->setAttribute(Qt::WA_TranslucentBackground, true);
            contentWidget->setAutoFillBackground(false);
        }

        @autoreleasepool
        {
            NSView *hostView = reinterpret_cast<NSView *>(sidebar->winId());
            if (!hostView)
                return;

            NSView *contentView = contentWidget ? reinterpret_cast<NSView *>(contentWidget->winId()) : nil;

            for (NSView *subview in hostView.subviews)
            {
                if ([subview isKindOfClass:[NSVisualEffectView class]])
                {
                    if (contentView && ([subview superview] == hostView))
                        [hostView addSubview:contentView positioned:NSWindowAbove relativeTo:subview];
                    return;
                }
            }

            NSVisualEffectView *effectView = [[[NSVisualEffectView alloc] initWithFrame:hostView.bounds] autorelease];
            effectView.autoresizingMask = (NSViewWidthSizable | NSViewHeightSizable);
            if (@available(macOS 10.14, *))
                effectView.material = NSVisualEffectMaterialSidebar;
            effectView.blendingMode = NSVisualEffectBlendingModeBehindWindow;
            effectView.state = NSVisualEffectStateFollowsWindowActiveState;

            if (contentView && ([contentView superview] == hostView))
                [hostView addSubview:effectView positioned:NSWindowBelow relativeTo:contentView];
            else
                [hostView addSubview:effectView positioned:NSWindowBelow relativeTo:nil];
        }
    }

    void observeSystemColorsChanged(QObject *receiver, const std::function<void ()> &callback)
    {
        if (!receiver || !callback)
            return;

        @autoreleasepool
        {
            const QPointer<QObject> guard {receiver};
            id token = [[[NSNotificationCenter defaultCenter]
                addObserverForName:NSSystemColorsDidChangeNotification
                            object:nil
                             queue:[NSOperationQueue mainQueue]
                        usingBlock:^(NSNotification *)
                        {
                            if (guard)
                                callback();
                        }] retain];

            QObject::connect(receiver, &QObject::destroyed, receiver, [token]()
            {
                [[NSNotificationCenter defaultCenter] removeObserver:token];
                [token release];
            });
        }
    }
}
