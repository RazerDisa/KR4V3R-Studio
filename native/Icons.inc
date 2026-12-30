// Vector icons rendered locally so a missing Windows symbol font cannot change the UI.
auto studioIcon = [](int symbol) {
    QIcon result;
    for (int variant=0; variant<2; ++variant) {
        QPixmap tile(96,96);
        tile.fill(Qt::transparent);
        QPainter ink(&tile);
        ink.setRenderHint(QPainter::Antialiasing);
        ink.scale(4,4);
        ink.setPen(QPen(QColor(variant ? (StudioLook::current()=="Aurora"?"#bba4ff":"#55ebca") : "#cdd9e0"),1.7,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
        auto line = [&ink](int a,int b,int c,int d){ ink.drawLine(a,b,c,d); };
        switch (symbol) {
        case 0:
            ink.drawRoundedRect(QRectF(2,5,14,14),3,3);
            line(16,10,22,6); line(22,6,22,18); line(22,18,16,14); break;
        case 1:
            line(2,7,12,2); line(12,2,22,7); line(22,7,12,12); line(12,12,2,7);
            line(2,12,12,17); line(12,17,22,12); line(2,17,12,22); line(12,22,22,17); break;
        case 2:
            for (int x : {5,12,19}) {
                int y = x==12 ? 8 : 15;
                line(x,3,x,y-2); line(x,y+2,x,21);
                ink.drawEllipse(QPointF(x,y),2.2,2.2);
            }
            break;
        case 3:
            for (int x : {3,14}) for (int y : {3,14}) ink.drawRoundedRect(QRectF(x,y,7,7),1.6,1.6);
            break;
        case 4:
            ink.drawEllipse(QRectF(3,3,18,18)); ink.drawEllipse(QRectF(7,7,10,10));
            line(12,12,21,3); line(18,6,18,2); line(18,6,22,6); break;
        case 5:
            ink.drawEllipse(QRectF(2,15,7,5)); ink.drawEllipse(QRectF(14,12,7,5));
            line(9,17,9,6); line(9,6,21,3); line(21,3,21,14); break;
        case 6:
            line(3,3,3,21); line(3,21,22,21); line(7,16,7,12); line(13,16,13,5); line(19,16,19,9); break;
        case 9:
            ink.drawRoundedRect(QRectF(2,3,20,15),3,3);line(7,21,17,21);line(12,18,12,21);break;
        case 10:
            ink.drawRoundedRect(QRectF(2,3,20,18),2,2);line(2,9,22,9);line(5,9,9,3);line(12,9,16,3);break;
        case 11:
            ink.drawArc(QRectF(5,4,14,16),0,180*16);line(5,12,3,18);line(19,12,21,18);line(3,18,21,18);line(10,21,14,21);break;
        case 12:
            ink.drawRoundedRect(QRectF(2,3,20,18),2,2);line(8,3,8,21);line(8,14,22,14);break;
        case 8:
            ink.drawArc(QRectF(2,3,20,20),-30*16,240*16); line(12,13,18,7); ink.drawEllipse(QPointF(12,13),2,2); break;
        case 13:
            ink.drawRoundedRect(QRectF(2,6,20,15),3,3);ink.drawEllipse(QPointF(12,13),4,4);
            line(7,6,9,3);line(9,3,15,3);line(15,3,17,6);break;
        case 14:
            ink.drawArc(QRectF(3,3,18,18),205*16,300*16);
            line(3,9,2,4);line(3,9,8,8);line(11,9,15,12);line(15,12,11,15);line(11,15,11,9);break;
        case 15: ink.drawEllipse(QPointF(12,13),8,8);line(10,2,14,2);line(12,6,12,13);line(12,13,16,15);break;
        case 16: line(4,9,10,9);line(10,9,18,4);line(18,4,18,18);line(18,18,10,14);line(10,14,4,14);line(4,14,4,9);line(7,14,9,20);line(21,9,21,13);break;
        case 17: ink.drawEllipse(QPointF(11,13),9,9);ink.drawEllipse(QPointF(11,13),4,4);line(11,13,21,3);line(17,3,21,3);line(21,3,21,7);break;
        case 20: ink.drawRoundedRect(QRectF(3,6,18,15),3,3);line(3,10,21,10);line(7,6,10,10);line(14,6,17,10);line(10,13,15,15);line(15,15,10,18);line(10,18,10,13);break;
        case 19: ink.drawRoundedRect(QRectF(3,4,18,14),4,4);line(7,18,6,22);line(6,22,12,18);line(7,9,17,9);line(7,13,13,13);break;
        case 21: line(12,2,14,9);line(14,9,21,9);line(21,9,15,13);line(15,13,18,20);line(18,20,12,16);line(12,16,6,20);line(6,20,9,13);line(9,13,3,9);line(3,9,10,9);line(10,9,12,2);break;
        case 22: ink.drawRoundedRect(QRectF(4,7,16,13),3,3);line(12,7,12,3);ink.drawEllipse(QPointF(9,13),1,1);ink.drawEllipse(QPointF(15,13),1,1);line(9,17,15,17);break;
        case 23: ink.drawRoundedRect(QRectF(3,4,18,12),2,2);line(12,16,12,21);line(8,21,16,21);line(10,7,15,10);line(15,10,10,13);line(10,13,10,7);break;
        case 24: line(6,2,18,2);line(18,2,18,22);line(18,22,12,16);line(12,16,6,22);line(6,22,6,2);break;
        case 26: ink.drawEllipse(QPointF(5,6),1.5,1.5);line(10,6,21,6);ink.drawEllipse(QPointF(5,12),1.5,1.5);line(10,12,21,12);ink.drawEllipse(QPointF(5,18),1.5,1.5);line(10,18,17,18);break;
        case 25: line(3,21,21,21);line(3,16,9,10);line(9,10,13,14);line(13,14,21,5);line(16,5,21,5);line(21,5,21,10);break;
        case 18: line(3,8,19,8);line(15,4,19,8);line(19,8,15,12);line(21,16,5,16);line(5,16,9,12);line(5,16,9,20);break;
        case 27: line(12,4,12,20);line(4,12,20,12);break;
        case 28:
            line(3,6,21,6);line(9,3,15,3);line(6,7,7,21);line(18,7,17,21);
            line(7,21,17,21);line(10,10,10,17);line(14,10,14,17);break;
        case 29: line(5,15,12,8);line(12,8,19,15);break;
        case 30: line(5,9,12,16);line(12,16,19,9);break;
        case 31:
            line(3,4,21,4);line(21,4,14,12);line(14,12,14,19);
            line(14,19,10,21);line(10,21,10,12);line(10,12,3,4);break;
        case 7:
            ink.translate(12,12);
            ink.drawEllipse(QPointF(0,0),3,3);
            ink.drawEllipse(QPointF(0,0),7,7);
            for (int i=0;i<8;i++) {line(0,7,0,10); ink.rotate(45);}
            break;
        }
        ink.end();
        result.addPixmap(tile,QIcon::Normal,variant ? QIcon::On : QIcon::Off);
    }
    return result;
};
