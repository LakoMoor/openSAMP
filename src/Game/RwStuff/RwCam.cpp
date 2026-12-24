#ifndef PLATFORM_LINUX // nothing here reads it; the Linux port has no DirectX SDK (docs/linux-port.md)
#include <d3d9.h>
#endif
#include <rwcore.h>

#include "../skeleton/skeleton.h"
#include "../Renderer/Draw.h"

#ifdef PLATFORM_LINUX
extern "C" void PortGetDynamicResolution(int *w, int *h);
#endif

void CameraSize(RwCamera *camera, RwRect *rect, RwReal viewWindow, RwReal aspectRatio)
{
    if (camera)
    {
        RwRect origSize;
        RwV2d vw;
        RwVideoMode videoMode;
        RwRect r;

        RwEngineGetVideoModeInfo(&videoMode, RwEngineGetCurrentVideoMode());

        origSize.w = RwRasterGetWidth(RwCameraGetRaster(camera));
        origSize.h = RwRasterGetHeight(RwCameraGetRaster(camera));

        if (!rect)
        {
#ifdef PLATFORM_LINUX
            int dynW = 0, dynH = 0;
            PortGetDynamicResolution(&dynW, &dynH);
            if (dynW > 0 && dynH > 0)
            {
                r.w = dynW;
                r.h = dynH;
            }
            else
#endif
            if (videoMode.flags & rwVIDEOMODEEXCLUSIVE)
            {
                r.w = videoMode.width;
                r.h = videoMode.height;
            }
            else
            {
                r.w = origSize.w;
                r.h = origSize.h;
            }

            r.x = r.y = 0;
            rect = &r;
        }

        if (origSize.w != rect->w || origSize.h != rect->h)
        {
            RwRaster *raster;
            RwRaster *zRaster;

            raster = RwCameraGetRaster(camera);
            zRaster = RwCameraGetZRaster(camera);

            raster->width = zRaster->width = rect->w;
            raster->height = zRaster->height = rect->h;
        }

        // widescreen (#5554, always on): landscape uses Hor+ (fixed vertical extent, wider horizontal);
        // portrait (rect->w < rect->h, e.g. mobile phones) uses Vert+ so horizontal FOV stays comfortable
        // and 3D pixels remain 100% square without tunnel-vision zoom or squishing.
        if (rect->w < rect->h && rect->w > 0)
        {
            vw.x = viewWindow * 0.68f;
            vw.y = vw.x * (RwReal)rect->h / (RwReal)rect->w;
        }
        else
        {
            vw.y = viewWindow / aspectRatio;
            vw.x = vw.y * rect->w / rect->h;
        }

        RwCameraSetViewWindow(camera, &vw);

        RsGlobal.screenWidth = rect->w;
        RsGlobal.screenHeight = rect->h;
    }
}

void CameraDestroy(RwCamera *camera)
{
    RwRaster *raster, *tmpRaster;
    RwFrame *frame;

    if (camera)
    {
        frame = RwCameraGetFrame(camera);
        if (frame)
        {
            RwCameraSetFrame(camera, NULL);
            RwFrameDestroy(frame);
        }

        raster = RwCameraGetRaster(camera);
        if (raster)
        {
            tmpRaster = raster->parent;

            RwRasterDestroy(raster);

            if (tmpRaster && tmpRaster != raster)
            {
                RwRasterDestroy(tmpRaster);
            }
        }

        raster = RwCameraGetZRaster(camera);
        if (raster)
        {
            tmpRaster = raster->parent;

            RwRasterDestroy(raster);

            if (tmpRaster && tmpRaster != raster)
            {
                RwRasterDestroy(tmpRaster);
            }
        }

        RwCameraDestroy(camera);
    }
}
