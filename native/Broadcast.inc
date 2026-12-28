#include <QApplication>
#include <QPushButton>
#include <QMessageBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDesktopServices>
#include <QLabel>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QUrl>
#include <QTimer>
#include <QVBoxLayout>
#include <QScopedValueRollback>
#include <QRegularExpression>

QString OBSBasic::StudioTwitchSlot() const
{
    const char *id=config_get_string(Config(),"StudioTwitch","Session");
    return id?QString::fromUtf8(id):QString();
}

QJsonObject OBSBasic::StudioTwitchCall(QString action,QString slot,QString client)
{
    if(studioTwitchBusy)return {};
    QScopedValueRollback<bool> lock(studioTwitchBusy,true);
    const auto base=QCoreApplication::applicationDirPath()+"/../../services/";
    QDialog box(QApplication::activeModalWidget()?QApplication::activeModalWidget():this);
    box.setWindowTitle(QStringLiteral("Twitch • KR4V3R Studio"));
    auto *layout=new QVBoxLayout(&box);
    auto *label=new QLabel(QStringLiteral("Подключаемся к Twitch…"),&box);
    label->setTextFormat(Qt::PlainText);
    label->setTextInteractionFlags(Qt::TextSelectableByMouse);
    layout->addWidget(label);
    auto *buttons=new QDialogButtonBox(QDialogButtonBox::Cancel,&box);
    buttons->button(QDialogButtonBox::Cancel)->setText(QStringLiteral("Отмена"));
    layout->addWidget(buttons);
    connect(buttons,&QDialogButtonBox::rejected,&box,&QDialog::reject);
    QProcess proc;
    proc.setStandardErrorFile(QProcess::nullDevice());
    QJsonObject result;
    auto readReply=[&](){
        while(proc.canReadLine()){
            const auto obj=QJsonDocument::fromJson(proc.readLine()).object();
            const auto code=obj.value("code").toString();
            if(action=="login"&&!code.isEmpty()){
                label->setText(QStringLiteral("Откройте twitch.tv/activate и введите код\n\n%1\n\nПодтвердите доступ для запуска эфира.").arg(code));
                QDesktopServices::openUrl(QUrl("https://www.twitch.tv/activate"));
            }else result=obj;
        }
    };
    connect(&proc,&QProcess::readyReadStandardOutput,&box,readReply);
    connect(&proc,&QProcess::finished,&box,[&](){readReply();box.accept();});
    connect(&proc,&QProcess::errorOccurred,&box,[&](){box.accept();});
    QTimer::singleShot(0,&box,[&](){
        proc.start(base+"voice/python.exe",QStringList{"-I",base+"twitch-broadcast.py",action,slot,client});
    });
    const auto accepted=box.exec()==QDialog::Accepted;
    disconnect(&proc,nullptr,&box,nullptr);
    if(proc.state()!=QProcess::NotRunning){proc.kill();proc.waitForFinished(1500);}
    if(!accepted)return {};
    if(result.isEmpty()||result.contains("error")){
        QMessageBox::warning(this,QStringLiteral("Twitch"),action=="logout"?
            QStringLiteral("Не удалось подтвердить отзыв доступа. Проверьте подключения в настройках Twitch."):
            result.value("error").toString()=="network"?QStringLiteral("Не удалось подключиться к Twitch. Проверьте соединение и повторите попытку."):
            QStringLiteral("Проверьте публичный Client ID и повторите вход в Twitch. Для эфира нужен доступ к ключу трансляции."));
        return {};
    }
    return result;
}
