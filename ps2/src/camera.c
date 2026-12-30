// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
#include "camera.h"
#include "affichage.h"

float ecran_aspect = 4 / 3.0f;
int ecran_cadre;

void camera_matrice(Mat4 vp, const Mat4 m, float fov, float pres, float loin)
{
    float g = 1 / tanf(fov / 2);
    float ex = g * (LARGEUR / 2) / 2047, ey = g * ecran_aspect * (HAUTEUR / 2) / 2047;
    float a = (pres + loin) / (pres - loin), b = 2 * pres * loin / (loin - pres);  // near = +1, far = -1
    const float *x = m[0], *y = m[1], *z = m[2], *oeil = m[3];
    for (int i = 0; i < 3; i++) {
        vp[i][0] = x[i] * ex;
        vp[i][1] = -y[i] * ey;
        vp[i][2] = -a * z[i];
        vp[i][3] = -z[i];
    }
    float d = scal(z, oeil);
    vp[3][0] = -scal(x, oeil) * ex;
    vp[3][1] = scal(y, oeil) * ey;
    vp[3][2] = a * d + b;
    vp[3][3] = d;
}

void camera_droite(Mat4 m, const float *oeil, const float *cible, const float *haut)
{
    float *x = m[0], *y = m[1], *z = m[2];
    for (int i = 0; i < 3; i++) {
        z[i] = oeil[i] - cible[i];
        m[3][i] = oeil[i];
        m[i][3] = 0;
    }
    m[3][3] = 1;
    normer(z);
    croix(x, haut, z);
    normer(x);
    croix(y, z, x);
}

void camera_regard(Mat4 m, const float *oeil, const float *cible, float roulis)
{
    float *x = m[0], *y = m[1];
    camera_droite(m, oeil, cible, (const float[]){0, 1, 0});
    if (roulis != 0) {
        float c = cosf(roulis), s = sinf(roulis);
        for (int i = 0; i < 3; i++) {
            float a = x[i], b = y[i];
            x[i] = c * a + s * b;
            y[i] = c * b - s * a;
        }
    }
}

void camera_vp(Mat4 vp, const float *oeil, const float *cible, float roulis, float fov)
{
    Mat4 m;
    camera_regard(m, oeil, cible, roulis);
    camera_matrice(vp, m, fov, PRES_JEU, LOIN_JEU);
}
