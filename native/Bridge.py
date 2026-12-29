client = 'plugins/obs-browser/panel/browser-panel-client.cpp'
if (root/client).exists():
    anchor = 'if (widget && !widget->script.empty())'
    script = read('MusicBridge.js')
    chunks = ')KRST"\nR"KRST('.join(script[i:i+4000] for i in range(0,len(script),4000))
    edit(client, anchor, 'if (widget) frame->ExecuteJavaScript(R"KRST(' + chunks + ')KRST", CefString(), 0);\n\t' + read('DockVisibility.inc') + anchor)
    anchor = '::OnJSDialog(CefRefPtr<CefBrowser>, const CefString &,'
    edit(client, anchor, anchor.replace(' &,',' &studioOrigin,'))
    edit(client, '#include <QClipboard>', '#include <QClipboard>\n#include <QDockWidget>\n#include <QAction>\n#include <QVariant>')
    anchor = 'QString parentTitle = widget->parentWidget()->windowTitle();'
    edit(client, anchor, """
    const auto request = QString::fromStdString(message_text.ToString());
    if (request.startsWith("KR4STUDIO/")) {
        if (widget && dialog_type == JSDIALOGTYPE_CONFIRM && request.size() < 4096) {
            QWidget *senderWidget = widget;
            const auto origin = QString::fromStdString(studioOrigin.ToString());
            QMetaObject::invokeMethod(senderWidget, [senderWidget,origin,request]() {
                auto *bridge = qApp->findChild<QAction *>("kr4MusicBridge",Qt::FindDirectChildrenOnly);
                if (!bridge || bridge->data().isValid()) return;
                bridge->setData(QVariantList{QVariant::fromValue(static_cast<QObject *>(senderWidget)),origin,request.mid(10)});
                bridge->trigger();
                bridge->setData(QVariant());
            },Qt::QueuedConnection);
        }
        callback->Continue(false,CefString());
        return true;
    }
    """ + anchor)
elif sys.platform == 'win32':
    raise RuntimeError('Missing browser panel')
