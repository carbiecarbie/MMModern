#include "platform/sdl/SdlCrtFilter.h"

#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

using namespace mmodern;

namespace {
void require(bool ok, const char *message) {
    if (!ok) throw std::runtime_error(std::string(message) + ": " + SDL_GetError());
}
// A white block on black: near it both glows add light, farther only the wide one.
void glow(SDL_Renderer *renderer, SdlCrtFilter &crt) {
    constexpr int w = 320, h = 200, ow = 1280, oh = 800, edge = 160;
    std::vector<Uint32> source(w*h, 0xff000000);
    for (int y = 40; y < 160; ++y) std::fill_n(source.begin() + y*w + 80, edge-80, 0xffffffff);
    std::unique_ptr<SDL_Texture, decltype(&SDL_DestroyTexture)> texture(
        SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, w,h), SDL_DestroyTexture);
    require(texture && SDL_UpdateTexture(texture.get(),nullptr,source.data(),w*4)==0,"Upload glow source");
    SDL_SetTextureScaleMode(texture.get(),SDL_ScaleModeNearest);
    for (auto aspect : {PictureAspect::FourThree, PictureAspect::Square}) {
        const auto rect = pictureRect(ow,oh,w,h,aspect);
        for (auto profile : {PictureFilter::CrtVga, PictureFilter::CrtPhosphor}) {
            SDL_SetRenderDrawColor(renderer,0,0,0,255);
            SDL_RenderClear(renderer);
            if (!crt.draw(renderer,texture.get(),w,h,rect,oh,profile)) throw std::runtime_error(crt.error());
            std::vector<Uint32> output(ow*oh);
            require(SDL_RenderReadPixels(renderer,nullptr,SDL_PIXELFORMAT_ARGB8888,output.data(),ow*4)==0,"Read glow pixels");
            // Average light in a column one game pixel wide, right of the block.
            const auto light = [&](double distance) {
                const double scale = double(rect.width)/w;
                const int left = rect.x+int(std::lround((edge+distance-0.5)*scale)), columns = int(std::lround(scale));
                double sum = 0;
                for (int y = oh*2/5; y < oh*3/5; ++y)
                    for (int x = 0; x < columns; ++x) sum += std::pow((output[y*ow+left+x]>>8&255)/255.0,2.2);
                return sum/columns/(oh/5);
            };
            const double beside = light(1.2), close = light(4), wide = light(12), distant = light(60);
            std::cout << pictureFilterName(profile) << " glow " << beside << ' ' << close << ' ' << wide << ' ' << distant << '\n';
            require(beside > 1.8*close, "Near glow surrounds a bright shape");
            require(wide > 0.001 && wide > 2*distant && close > wide, "Wide glow spreads and fades with distance");
        }
    }
}
int exercise(SDL_Renderer *renderer, int argc, char **argv) {
    constexpr int w = 320, h = 200, ow = 1280, oh = 800;
    std::unique_ptr<SDL_Surface, decltype(&SDL_FreeSurface)> input(nullptr, SDL_FreeSurface);
    if (argc == 3) {
        input.reset(SDL_LoadBMP(argv[1]));
        require(input && input->w == w && input->h == h, "Expected a native 320x200 BMP");
    }
    std::vector<Uint32> source(w*h, 0xff808080);
    for (int y = 0; y < h/2; ++y) std::fill_n(source.begin() + y*w, w/2, 0xff0090c0);
    if (input) require(SDL_ConvertPixels(w,h,input->format->format,input->pixels,input->pitch,
                          SDL_PIXELFORMAT_ARGB8888,source.data(),w*4) == 0,"Convert frame");
    std::unique_ptr<SDL_Texture, decltype(&SDL_DestroyTexture)> texture(
        SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, w,h), SDL_DestroyTexture);
    require(texture && SDL_UpdateTexture(texture.get(),nullptr,source.data(),w*4)==0,"Upload CRT source");
    SDL_SetTextureScaleMode(texture.get(),SDL_ScaleModeNearest);
    SdlCrtFilter crt;
    for (auto aspect : {PictureAspect::FourThree, PictureAspect::Square}) {
        const auto rect = pictureRect(ow,oh,w,h,aspect);
        for (auto profile : {PictureFilter::Off, PictureFilter::CrtVga, PictureFilter::CrtPhosphor}) {
            SDL_SetRenderDrawColor(renderer,0,0,0,255);
            SDL_RenderClear(renderer);
            if (profile == PictureFilter::Off) {
                SDL_Rect dest{rect.x,rect.y,rect.width,rect.height};
                require(SDL_RenderCopy(renderer,texture.get(),nullptr,&dest)==0,"Draw reference");
            } else {
                if (!crt.draw(renderer,texture.get(),w,h,rect,oh,profile)) throw std::runtime_error(crt.error());
            }
            std::vector<Uint32> output(ow*oh);
            require(SDL_RenderReadPixels(renderer,nullptr,SDL_PIXELFORMAT_ARGB8888,output.data(),ow*4)==0,"Read CRT pixels");
            if (input) {
                const auto name = std::string(argv[2]) + "-" + std::string(pictureFilterName(profile)) +
                                  (aspect == PictureAspect::Square ? "-square.bmp" : "-4x3.bmp");
                std::unique_ptr<SDL_Surface,decltype(&SDL_FreeSurface)> surface(
                    SDL_CreateRGBSurfaceWithFormatFrom(output.data(),ow,oh,32,ow*4,SDL_PIXELFORMAT_ARGB8888),SDL_FreeSurface);
                require(surface && SDL_SaveBMP(surface.get(),name.c_str())==0,"Save CRT readback");
            } else {
                if (rect.x > 0) require((output[oh/2*ow+rect.x-1]&0xffffffu)==0,"Black side border");
                const auto sky = output[oh/4*ow+rect.x+rect.width/4];
                require((sky&255)>100 && ((sky>>16)&255)<40,"Top-left quadrant retains its orientation and colour");
                // Bottom-right quadrant: flat grey, away from the coloured edge.
                const auto grey = [&](int x, int y) { return int(output[y*ow+x]&255); };
                const int gx = ow/2+40, gy = oh*3/4;
                int columnLow=255, columnHigh=0, rowLow=255, rowHigh=0;
                double light=0;
                for (int i=0; i<48; ++i) {
                    columnLow=std::min(columnLow,grey(gx+i,gy)); columnHigh=std::max(columnHigh,grey(gx+i,gy));
                    int row=0;
                    for (int x=0; x<48; ++x) { row+=grey(gx+x,gy+i); light+=std::pow(grey(gx+x,gy+i)/255.0,2.2); }
                    rowLow=std::min(rowLow,row/48); rowHigh=std::max(rowHigh,row/48);
                }
                light /= 48*48*std::pow(128/255.0,2.2);
                const int columns = columnHigh-columnLow, rows = rowHigh-rowLow;
                if (profile == PictureFilter::Off) {
                    require(columns == 0 && rows == 0 && std::abs(light-1) < 0.02, "Off leaves flat grey flat");
                } else if (profile == PictureFilter::CrtVga) {
                    require(rows <= 3, "VGA Monitor shows no dark gaps between lines");
                    require(columns >= 4 && columns <= 16, "VGA Monitor keeps a faint texture");
                    require(light > 1.02 && light < 1.12, "VGA Monitor keeps the picture's light");
                } else {
                    require(rows >= 12, "Stylized CRT shows its lines at Deck resolution");
                    require(columns >= 8 && columnLow > 70 && columnHigh < 215, "Stylized CRT texture leaves grey readable");
                    require(light > 1.08 && light < 1.30, "Stylized CRT keeps the picture's light");
                }
                // SDL draws the original pointer and F11 label after direct GL.
                // A subsequent SDL texture copy must use its own shader and viewport.
                SDL_Rect sourceRect{0,0,1,1}, marker{rect.x+12,rect.y+12,8,8};
                require(SDL_RenderCopy(renderer,texture.get(),&sourceRect,&marker)==0,"Draw SDL overlay after CRT");
                Uint32 sample = 0;
                SDL_Rect pixel{marker.x+4,marker.y+4,1,1};
                require(SDL_RenderReadPixels(renderer,&pixel,SDL_PIXELFORMAT_ARGB8888,&sample,4)==0 &&
                        (sample&0xffffffu)==(source[0]&0xffffffu),"SDL overlay retains its original pixels");
            }
            SDL_RenderPresent(renderer);
        }
    }
    if (!input) glow(renderer,crt);
    return 0;
}
}

int main(int argc,char **argv) {
    SDL_SetMainReady();
    if (SDL_Init(SDL_INIT_VIDEO)!=0) return 77;
    struct Quit { ~Quit(){SDL_Quit();} } quit;
    std::unique_ptr<SDL_Window,decltype(&SDL_DestroyWindow)> window(
        SDL_CreateWindow("MMModern CRT readback",0,0,1280,800,SDL_WINDOW_HIDDEN|SDL_WINDOW_OPENGL),SDL_DestroyWindow);
    if (!window) { std::cout << "No desktop OpenGL window: " << SDL_GetError() << '\n'; return 77; }
    SDL_SetHint(SDL_HINT_RENDER_DRIVER,"opengl");
    std::unique_ptr<SDL_Renderer,decltype(&SDL_DestroyRenderer)> renderer(
        SDL_CreateRenderer(window.get(),-1,SDL_RENDERER_ACCELERATED),SDL_DestroyRenderer);
    SDL_RendererInfo info{};
    if (!renderer || SDL_GetRendererInfo(renderer.get(),&info) || std::string(info.name)!="opengl") {
        std::cout << "No desktop OpenGL renderer\n"; return 77;
    }
    try { return exercise(renderer.get(),argc,argv); }
    catch (const std::exception &e) { std::cerr << e.what() << '\n'; return 1; }
}
