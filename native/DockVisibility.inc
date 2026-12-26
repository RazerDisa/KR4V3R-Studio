if (widget) {
        auto *panelView = widget;
        QMetaObject::invokeMethod(panelView,[panelView]() {
            for (auto *parent=panelView->parentWidget();parent;parent=parent->parentWidget()) {
                auto *dockWidget=qobject_cast<QDockWidget *>(parent);
                if (!dockWidget) continue;
                auto notify=[panelView](bool visible) {
                    panelView->executeJavaScript(visible ?
                        "window.dispatchEvent(new Event('kr4-dock-show'))" :
                        "window.dispatchEvent(new Event('kr4-dock-hide'))");
                };
                if (!panelView->property("kr4Visibility").toBool()) {
                    QObject::connect(dockWidget,&QDockWidget::visibilityChanged,panelView,notify);
                    panelView->setProperty("kr4Visibility",true);
                }
                if(dockWidget->windowTitle()==QStringLiteral("KR4V3R Music")){
                    if(!panelView->findChild<QAction *>("kr4ReloadMusic")){
                        auto *reload=new QAction(panelView);
                        reload->setObjectName("kr4ReloadMusic");
                        QObject::connect(reload,&QAction::triggered,panelView,[panelView](){
                            panelView->executeJavaScript("window.location.reload()");
                        });
                    }
                    auto *levels=panelView->findChild<QAction *>("kr4MusicLevels");
                    if(!levels){
                        levels=new QAction(panelView);
                        levels->setObjectName("kr4MusicLevels");
                        QObject::connect(levels,&QAction::triggered,panelView,[panelView,levels](){
                            const auto code=QStringLiteral("window.dispatchEvent(new CustomEvent('kr4-levels',{detail:[%1]}))").arg(levels->data().toString()).toUtf8();
                            panelView->executeJavaScript(code.constData());
                        });
                    }
                    levels->setData(QVariant());
                }
                notify(dockWidget->isVisible());
                break;
            }
        },Qt::QueuedConnection);
    }
