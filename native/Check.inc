if(qEnvironmentVariable("KR4V3R_UI_CHECK")=="1"){
    QTimer::singleShot(22000,this,[this,mixKey](){
        const QStringList labels{QStringLiteral("Микрофон"),QStringLiteral("Игра"),"Discord",QStringLiteral("Заказы музыки"),QStringLiteral("Алерты"),QStringLiteral("Озвучка")};
        auto scene=GetCurrentScene();
        if(!scene || !qEnvironmentVariableIsSet("GITHUB_ACTIONS"))return;
        for(int i=0;i<labels.size();++i){
            OBSSourceAutoRelease src=obs_source_create("ffmpeg_source",labels.at(i).toUtf8().constData(),nullptr,nullptr);
            if(!src)continue;
            for(int j=0;j<3;++j) studio_set_gain(src,j,i==3?(j==0?15:j==1?60:0):i==4?(j==0?25:j==1?80:0):100-i*5);
            obs_scene_add(scene,src);
        }
        mixKey->click();
    });
    QTimer::singleShot(24900,this,[this,matrix,deckKey](){
        if(matrix->isVisible())grab().save("studio-router.png");
        deckKey->click();
    });
    QTimer::singleShot(26800,this,[this,closePage,sceneKey](){
        grab().save("studio-deck.png");closePage();sceneKey->click();
    });
    QTimer::singleShot(28500,this,[this,layoutKey](){
        grab().save("studio-editor.png");layoutKey->click();
    });
}
