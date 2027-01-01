// SPDX-License-Identifier: GPL-3.0-or-later
#include "update/ios_url_opener.h"

#import <Foundation/Foundation.h>
#import <UIKit/UIKit.h>

void openIosUrl(const QByteArray &url, std::function<void(bool opened)> done)
{
    // The address is already percent-encoded, so it is taken as it is.
    NSString *text = [[NSString alloc] initWithBytes:url.constData() length:static_cast<NSUInteger>(url.size())
                                            encoding:NSASCIIStringEncoding];
    NSURL *address = text ? [NSURL URLWithString:text] : nil;
    if (!address) {
        done(false);
        return;
    }
    // Copied into the block, which UIKit calls on the main thread.
    const std::function<void(bool)> answer = std::move(done);
    [UIApplication.sharedApplication openURL:address
                                     options:@{}
                           completionHandler:^(BOOL success) {
                               answer(success == YES);
                           }];
}
