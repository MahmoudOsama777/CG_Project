# Computer Graphics Project

A Windows OpenGL/GLUT Connect Four game created with C++ in Visual Studio 2012.

## Open the Project in Visual Studio 2012

### Requirements

- Microsoft Visual Studio 2012 with the C++ desktop development tools
- Windows SDK
- GLUT headers and libraries

The project uses:

- Visual Studio 2012 platform toolset `v110`
- Win32/32-bit configuration
- OpenGL, GLU, and GLUT
- `opengl32.lib`, `glu32.lib`, and `glut32.lib`

### Steps

1. Install Visual Studio 2012 and make sure the C++ tools are included.
2. Download or install a Windows GLUT package, such as freeglut or the classic `glut32.dll` package.
3. Copy or configure the following files if they are not already available to Visual Studio:
   - `gl.h` and `glut.h` in an include directory
   - `glut32.lib` in a library directory
   - `glut32.dll` in the project output directory or a directory listed in `PATH`
4. Clone or copy this repository to a local folder.
5. Open Visual Studio 2012.
6. Select **File > Open > Project/Solution**.
7. Browse to:

   ```text
   CG_Project\CG_Project.sln
   ```

8. Select **Open**.
9. In the toolbar, choose **Debug** and **Win32**.
10. Press **F7** to build the project, or select **Build > Build Solution**.
11. Press **F5** to run with debugging, or press **Ctrl+F5** to run without debugging.

If Visual Studio displays an error for `glut.h`, `glut32.lib`, or `glut32.dll`, verify that the GLUT files are installed for the 32-bit build and that they are included in the project's include and library paths.

## Controls

- **Left Arrow**: Move the selected column left
- **Right Arrow**: Move the selected column right
- **Space**: Drop a disc
- **R**: Start a new game
- **Esc**: Exit the game

## Team

- Mahmoud Osama Salah Taha
- Mohamed Adly Mohamed Ali
- Ahmed Nasser Ahmed Abdel Hamid
- Ali Osama Ali Meselhy
- Mostafa Ibrahim Moawad El Shekh Ali
