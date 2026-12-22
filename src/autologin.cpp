#include "autologin.h"

void injectAutoLoginJS(QWebEngineView *webView, Configuration *config) {
    QString js = QString(R"(
        (function () {
            if (window.qioskAutoLogin) return;
            window.qioskAutoLogin = true;

            // Loxone web UI 17+ uses data-testid, older versions id/class.
            const USERNAME = '[data-testid="wi-username"] input, #username';
            const PASSWORD = '[data-testid="wi-password"] input, #password';
            const BUTTON = '[data-testid="wi-connect"] button, .login-form__connect-button';

            // Limits so that a rejected password cannot hammer the Miniserver.
            const MAX_ATTEMPTS = 3;
            const RETRY_DELAY_MS = 30000;
            const FORM_GONE_RESET_MS = 60000;

            let attempts = 0;
            let pending = false;
            let goneTimer = null;

            function setValue(input, value) {
                // React ignores a plain "input.value = x", it needs the native setter and an input event.
                Object.getOwnPropertyDescriptor(HTMLInputElement.prototype, 'value').set.call(input, value);
                input.dispatchEvent(new Event('input', { bubbles: true }));
                input.dispatchEvent(new Event('change', { bubbles: true }));
            }

            // A form kept hidden in the DOM counts as not present.
            function findVisible(selector) {
                return Array.from(document.querySelectorAll(selector)).find((el) => el.getClientRects().length > 0);
            }

            function login() {
                const username = findVisible(USERNAME);
                const password = findVisible(PASSWORD);
                if (!username || !password) {
                    if (attempts > 0 && goneTimer === null) {
                        goneTimer = setTimeout(() => { attempts = 0; goneTimer = null; }, FORM_GONE_RESET_MS);
                    }
                    return;
                }
                clearTimeout(goneTimer);
                goneTimer = null;
                if (pending || attempts >= MAX_ATTEMPTS) return;

                pending = true;
                setValue(username, '%1');
                setValue(password, '%2');

                // Give the UI a moment to enable the button.
                setTimeout(() => {
                    const button = findVisible(BUTTON);
                    if (button && !button.disabled && button.getAttribute('aria-disabled') !== 'true') {
                        attempts++;
                        console.log('qiosk autologin: submitting, attempt ' + attempts);
                        button.click();
                        setTimeout(() => { pending = false; login(); }, RETRY_DELAY_MS);
                    } else {
                        console.log('qiosk autologin: login button not ready');
                        setTimeout(() => { pending = false; login(); }, 5000);
                    }
                }, 1000);
            }

            new MutationObserver(login).observe(document.body, { childList: true, subtree: true, attributes: true });
            document.fonts.ready.then(() => { document.body.style.visibility = 'visible'; });
            document.body.style.visibility = 'hidden';
            login();
        })();
    )").arg(config->getAutologinUsername(), config->getAutologinPassword());

    webView->page()->runJavaScript(js);
}
