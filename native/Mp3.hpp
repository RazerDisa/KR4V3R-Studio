// MP3 to mono 16 bit 24 kHz with the FFmpeg libraries OBS already ships.
extern "C" {
#include <libavcodec/avcodec.h>
}
namespace StudioVoices {
static QByteArray mp3(const QByteArray &file){
    const auto *codec=avcodec_find_decoder(AV_CODEC_ID_MP3);
    if(!codec||file.isEmpty())return {};
    std::unique_ptr<AVCodecContext,void(*)(AVCodecContext *)> ctx(avcodec_alloc_context3(codec),[](AVCodecContext *p){avcodec_free_context(&p);});
    std::unique_ptr<AVCodecParserContext,void(*)(AVCodecParserContext *)> parser(av_parser_init(AV_CODEC_ID_MP3),av_parser_close);
    std::unique_ptr<AVPacket,void(*)(AVPacket *)> packet(av_packet_alloc(),[](AVPacket *p){av_packet_free(&p);});
    std::unique_ptr<AVFrame,void(*)(AVFrame *)> frame(av_frame_alloc(),[](AVFrame *p){av_frame_free(&p);});
    if(!ctx||!parser||!packet||!frame||avcodec_open2(ctx.get(),codec,nullptr)<0)return {};
    QByteArray pcm;int rate=0;
    auto collect=[&]{
        while(avcodec_receive_frame(ctx.get(),frame.get())>=0){
            const bool planar=frame->format==AV_SAMPLE_FMT_FLTP,shorts=frame->format==AV_SAMPLE_FMT_S16P||(frame->format==AV_SAMPLE_FMT_S16&&frame->ch_layout.nb_channels==1);
            if((!planar&&!shorts)||frame->ch_layout.nb_channels<1)continue;
            if(!rate)rate=frame->sample_rate;
            if(rate!=frame->sample_rate)continue;
            for(int i=0;i<frame->nb_samples;++i){
                double sum=0;
                for(int c=0;c<frame->ch_layout.nb_channels;++c)sum+=planar?double(reinterpret_cast<const float *>(frame->extended_data[c])[i])*32767:double(reinterpret_cast<const int16_t *>(frame->extended_data[c])[i]);
                const auto value=qint16(qBound(-32767.,sum/frame->ch_layout.nb_channels,32767.));
                pcm.append(reinterpret_cast<const char *>(&value),2);
            }
        }
    };
    QByteArray data=file+QByteArray(AV_INPUT_BUFFER_PADDING_SIZE,0);
    const auto *at=reinterpret_cast<const uint8_t *>(data.constData());
    int left=int(file.size());
    while(left>0){
        const int used=av_parser_parse2(parser.get(),ctx.get(),&packet->data,&packet->size,at,left,AV_NOPTS_VALUE,AV_NOPTS_VALUE,0);
        if(used<0)break;
        at+=used;left-=used;
        if(packet->size&&avcodec_send_packet(ctx.get(),packet.get())>=0)collect();
        if(!used&&!packet->size)break;
    }
    av_parser_parse2(parser.get(),ctx.get(),&packet->data,&packet->size,nullptr,0,AV_NOPTS_VALUE,AV_NOPTS_VALUE,0);
    if(packet->size&&avcodec_send_packet(ctx.get(),packet.get())>=0)collect();
    avcodec_send_packet(ctx.get(),nullptr);collect();
    return resample(pcm,rate,1);
}
}
