/******************************************************************************
This file is part of the Newcastle PS5 Tutorial Series

Author:Rich Davison
Contact:richgdavison@gmail.com
License: MIT (see LICENSE file at the top of the source tree)
*//////////////////////////////////////////////////////////////////////////////
#include "PS5Window.h"
#include "Pad.h"
#include <ps5-logger.hpp>
#include <sys\_defines\_sce_ok.h>

using namespace NCL;
using namespace PS5;

PS5Window::PS5Window(const std::string& title, int sizeX, int sizeY) {
  windowTitle = title;
  size.x = sizeX;
  size.y = sizeY;

  SceUserServiceInitializeParams params;
  memset((void*)&params, 0, sizeof(params));
  params.priority = SCE_KERNEL_PRIO_FIFO_DEFAULT;
  PS5_ASSERT(sceUserServiceInitialize(&params) == SCE_OK,
             "Failed to initialize user service.");

  SceUserServiceUserId userId;
  int ret = sceUserServiceGetInitialUser(&userId);

  PS5_ASSERT(ret == SCE_OK, "Failed to get initial user");

  int padRet = scePadInit();
  PS5_ASSERT(padRet == SCE_OK, "Failed to initialize pad service: %d", padRet);

  testController = new PS5Controller(userId);

  keyboard = new DummyKeyboard();
  mouse = new DummyMouse();

  PS5_DEBUG("PS5 Window created with title: ", title, ", size : ", sizeX, "x",
            sizeY);
}

PS5Window::~PS5Window(void) { sceUserServiceTerminate(); }

bool PS5Window::InternalUpdate() {
  testController->Update(1.0f);
  return true;
}