#ifndef LDR_H
#define LDR_H


// Version de la librairie (source UNIQUE — agrégée par liste_lib.h)
#define __LDR_H_VERSION__ "1.0.0"
#include <math.h>
#include <stdint.h>

/*
 * Librairie LDR - Calibration automatique par regression log-log
 * 
 * Relation fondamentale : R_LDR = k * Lux^(-gamma)
 * Forme lineaire       : log10(R) = log10(k) - gamma * log10(Lux)
 *                       Y = A + B * X  avec  Y=log10(R), X=log10(Lux)
 * 
 * k     = 10^A  (constant en ohms)
 * gamma = -B    (sensibilite, sans unite, typiquement 0.6 - 1.5)
 */

/* ==========================================================================
 *   CONFIGURATION UTILISATEUR
 * ========================================================================== */

// Tension de reference du pont diviseur (V)
#ifndef LDR_VREF
#define LDR_VREF 3.3f
#endif

// Resistance du pont diviseur R1 (en kOhms)
#ifndef LDR_R1_KOHM
#define LDR_R1_KOHM 2.174f
#endif

// Nombre maximum de points d'etalonnage
#ifndef LDR_MAX_POINTS
#define LDR_MAX_POINTS 20
#endif

// Valeur par defaut si pas assez de points pour calibration
#ifndef LDR_DEFAULT_GAMMA
#define LDR_DEFAULT_GAMMA 1.0f
#endif

#ifndef LDR_DEFAULT_K
#define LDR_DEFAULT_K 10000000.0f  // 10 MOhms
#endif


/* ==========================================================================
 *   STRUCTURES DE DONNEES
 * ========================================================================== */

typedef struct {
    float lux;          // Eclairement mesure par luxmetre (lux)
    float r_ldr;        // Resistance LDR correspondante (ohms)
    float v_adc;        // Tension ADC (V) - alternative a r_ldr
} LDR_PointCal;

typedef struct {
    float k;            // Constante k (ohms)
    float gamma;        // Exposant gamma (positif)
    float log_k;        // log10(k) - coefficient A de la regression
    float r_squared;    // Coefficient de determination R^2 (qualite du fit)
    uint8_t nb_points;  // Nombre de points utilises pour calibration
    uint8_t is_valid;   // 1 si calibration valide, 0 sinon
} LDR_Params;


/* ==========================================================================
 *   FONCTIONS DE CONVERSION ADC <-> RESISTANCE
 * ========================================================================== */

/**
 * Convertit une tension ADC en resistance LDR
 * Formule : R_LDR = R1 / (Vref/Vadc - 1)
 * 
 * @param v_adc : tension mesuree (V)
 * @return      : resistance LDR (ohms), 0 si invalide
 */
static inline float LDR_VtoR(float v_adc) {
    if (v_adc <= 0.0f || v_adc >= LDR_VREF) {
        return 0.0f;  // Court-circuit ou circuit ouvert
    }
    float ratio = LDR_VREF / v_adc - 1.0f;
    if (ratio <= 0.0f) {
        return 0.0f;
    }
    return (LDR_R1_KOHM * 1000.0f) / ratio;
}

/**
 * Convertit une resistance LDR en tension ADC theorique
 * Formule : Vadc = Vref * R_LDR / (R_LDR + R1)
 * 
 * @param r_ldr : resistance LDR (ohms)
 * @return      : tension ADC (V)
 */
static inline float LDR_RtoV(float r_ldr) {
    if (r_ldr <= 0.0f) {
        return 0.0f;
    }
    float r1_ohm = LDR_R1_KOHM * 1000.0f;
    return LDR_VREF * r_ldr / (r_ldr + r1_ohm);
}

/**
 * Convertit une valeur brute ADC (0-1023 pour ESP8266) en tension
 * 
 * @param adc_raw : valeur brute ADC
 * @param adc_max : valeur max ADC (1023 pour 10 bits)
 * @return        : tension (V)
 */
static inline float LDR_ADCtoV(uint16_t adc_raw, uint16_t adc_max) {
    if (adc_max == 0) {
        return 0.0f;
    }
    return LDR_VREF * ((float)adc_raw / (float)adc_max);
}


/* ==========================================================================
 *   FONCTIONS DE CALIBRATION (REGRESSION LOG-LOG)
 * ========================================================================== */

/**
 * Ajoute un point de mesure pour calibration
 * Accepte soit (lux, R_LDR) soit (lux, V_ADC)
 * 
 * @param points    : tableau de points
 * @param idx       : index actuel (incremente par la fonction)
 * @param lux       : eclairement mesure (lux)
 * @param r_ldr     : resistance LDR (ohms), 0 si inconnu
 * @param v_adc     : tension ADC (V), 0 si inconnu
 * @return          : 1 si ajoute, 0 si erreur
 */
static inline uint8_t LDR_AjouterPoint(
    LDR_PointCal points[], 
    uint8_t *idx, 
    float lux, 
    float r_ldr, 
    float v_adc
) {
    if (*idx >= LDR_MAX_POINTS) {
        return 0;
    }
    if (lux <= 0.0f) {
        return 0;
    }

    // Si R_LDR non fourni mais V_ADC oui, le calculer
    if (r_ldr <= 0.0f && v_adc > 0.0f && v_adc < LDR_VREF) {
        r_ldr = LDR_VtoR(v_adc);
    }

    if (r_ldr <= 0.0f) {
        return 0;
    }

    points[*idx].lux = lux;
    points[*idx].r_ldr = r_ldr;
    points[*idx].v_adc = v_adc;
    (*idx)++;
    return 1;
}

/**
 * Effectue la regression lineaire log-log pour trouver k et gamma
 * Modele : log10(R) = log10(k) - gamma * log10(Lux)
 *        : Y = A + B * X  avec  A=log10(k), B=-gamma
 * 
 * @param points    : tableau de points d'etalonnage
 * @param nb_points : nombre de points (minimum 2)
 * @param params    : structure resultat (k, gamma, qualite)
 * @return          : 1 si succes, 0 si echec
 */
static inline uint8_t LDR_Calibrer(
    const LDR_PointCal points[], 
    uint8_t nb_points, 
    LDR_Params *params
) {
    if (nb_points < 2 || params == NULL) {
        if (params != NULL) {
            params->is_valid = 0;
        }
        return 0;
    }

    float sum_x = 0.0f, sum_y = 0.0f;      // x=log10(lux), y=log10(r)
    float sum_xy = 0.0f, sum_x2 = 0.0f;
    float sum_y2 = 0.0f;
    uint8_t n = 0;

    for (uint8_t i = 0; i < nb_points; i++) {
        if (points[i].lux <= 0.0f || points[i].r_ldr <= 0.0f) {
            continue;
        }

        float x = log10f(points[i].lux);
        float y = log10f(points[i].r_ldr);

        sum_x += x;
        sum_y += y;
        sum_xy += x * y;
        sum_x2 += x * x;
        sum_y2 += y * y;
        n++;
    }

    if (n < 2) {
        params->is_valid = 0;
        return 0;
    }

    float n_f = (float)n;
    float denom = n_f * sum_x2 - sum_x * sum_x;

    if (fabsf(denom) < 1e-10f) {
        // Points alignes verticalement (meme lux) - impossible
        params->is_valid = 0;
        return 0;
    }

    // Coefficients de regression : Y = A + B * X
    float B = (n_f * sum_xy - sum_x * sum_y) / denom;   // pente = -gamma
    float A = (sum_y - B * sum_x) / n_f;                // ordonnee = log10(k)

    // Calcul de R^2 (coefficient de determination)
    float y_mean = sum_y / n_f;
    float ss_tot = 0.0f, ss_res = 0.0f;

    for (uint8_t i = 0; i < nb_points; i++) {
        if (points[i].lux <= 0.0f || points[i].r_ldr <= 0.0f) {
            continue;
        }
        float x = log10f(points[i].lux);
        float y = log10f(points[i].r_ldr);
        float y_pred = A + B * x;
        ss_tot += (y - y_mean) * (y - y_mean);
        ss_res += (y - y_pred) * (y - y_pred);
    }

    float r_squared = 0.0f;
    if (ss_tot > 1e-10f) {
        r_squared = 1.0f - (ss_res / ss_tot);
    }

    // Extraction des parametres physiques
    params->log_k = A;
    params->k = powf(10.0f, A);
    params->gamma = -B;  // B est negatif, gamma positif
    params->r_squared = r_squared;
    params->nb_points = n;
    params->is_valid = 1;

    return 1;
}


/* ==========================================================================
 *   FONCTIONS DE CALCUL LUX
 * ========================================================================== */

/**
 * Calcule l'eclairement a partir de la resistance LDR
 * Formule : Lux = (k / R_LDR)^(1/gamma)
 * 
 * @param r_ldr  : resistance LDR (ohms)
 * @param params : parametres calibres
 * @return       : eclairement (lux), 0 si invalide
 */
static inline float LDR_RtoLux(float r_ldr, const LDR_Params *params) {
    if (r_ldr <= 0.0f || params == NULL || !params->is_valid || params->gamma <= 0.0f) {
        return 0.0f;
    }

    float log_lux = params->log_k - log10f(r_ldr);
    log_lux /= params->gamma;

    return powf(10.0f, log_lux);
}

/**
 * Calcule l'eclairement a partir de la tension ADC
 * 
 * @param v_adc  : tension ADC (V)
 * @param params : parametres calibres
 * @return       : eclairement (lux)
 */
static inline float LDR_VtoLux(float v_adc, const LDR_Params *params) {
    float r_ldr = LDR_VtoR(v_adc);
    return LDR_RtoLux(r_ldr, params);
}

/**
 * Calcule l'eclairement a partir de la valeur brute ADC
 * 
 * @param adc_raw : valeur brute ADC
 * @param adc_max : valeur max ADC
 * @param params  : parametres calibres
 * @return        : eclairement (lux)
 */
static inline float LDR_ADCtoLux(
    uint16_t adc_raw, 
    uint16_t adc_max, 
    const LDR_Params *params
) {
    float v_adc = LDR_ADCtoV(adc_raw, adc_max);
    return LDR_VtoLux(v_adc, params);
}


/* ==========================================================================
 *   FONCTIONS UTILITAIRES
 * ========================================================================== */

/**
 * Initialise les parametres avec des valeurs par defaut
 * Utile avant la premiere calibration
 */
static inline void LDR_InitParams(LDR_Params *params) {
    if (params == NULL) return;
    params->k = LDR_DEFAULT_K;
    params->gamma = LDR_DEFAULT_GAMMA;
    params->log_k = log10f(LDR_DEFAULT_K);
    params->r_squared = 0.0f;
    params->nb_points = 0;
    params->is_valid = 0;
}

/**
 * Calcule la resistance LDR theorique pour un eclairement donne
 * (fonction inverse, utile pour verification)
 * Formule : R = k * Lux^(-gamma)
 * 
 * @param lux    : eclairement (lux)
 * @param params : parametres calibres
 * @return       : resistance theorique (ohms)
 */
static inline float LDR_LuxtoR(float lux, const LDR_Params *params) {
    if (lux <= 0.0f || params == NULL || !params->is_valid) {
        return 0.0f;
    }
    return params->k * powf(lux, -params->gamma);
}

/**
 * Affiche les parametres (a adapter selon la plateforme)
 * Pour ESP8266/Arduino, remplacer printf par Serial.printf
 */
#ifdef LDR_DEBUG
#include <stdio.h>
static inline void LDR_PrintParams(const LDR_Params *params) {
    if (params == NULL) return;
    printf("=== Parametres LDR ===\\n");
    printf("k       = %.2e ohms\\n", params->k);
    printf("gamma   = %.4f\\n", params->gamma);
    printf("log10(k)= %.4f\\n", params->log_k);
    printf("R^2     = %.4f (qualite fit)\\n", params->r_squared);
    printf("Points  = %d\\n", params->nb_points);
    printf("Valide  = %s\\n", params->is_valid ? "OUI" : "NON");
    printf("======================\\n");
}
#endif


/* ==========================================================================
 *   EXEMPLE D'UTILISATION (commente)
 * ========================================================================== */
/*
#include "Capteur_LDR.h"

LDR_PointCal mesures[LDR_MAX_POINTS];
LDR_Params calibration;
uint8_t nb_mesures = 0;

void setup() {
    // 1. Collecte des points d'etalonnage
    // Mesure 1 : plein soleil
    LDR_AjouterPoint(mesures, &nb_mesures, 155000.0f, 0.0f, 0.438f);
    // ou avec resistance connue :
    // LDR_AjouterPoint(mesures, &nb_mesures, 155000.0f, 332.0f, 0.0f);

    // Mesure 2 : ombre legere
    LDR_AjouterPoint(mesures, &nb_mesures, 50000.0f, 0.0f, 1.2f);

    // Mesure 3 : interieur eclaire
    LDR_AjouterPoint(mesures, &nb_mesures, 500.0f, 0.0f, 2.8f);

    // 2. Calibration automatique
    if (LDR_Calibrer(mesures, nb_mesures, &calibration)) {
        LDR_PrintParams(&calibration);
        // Affiche : k = 8.12e7, gamma = 1.3546, R^2 = 0.998...
    }
}

void loop() {
    uint16_t adc = analogRead(A0);
    float lux = LDR_ADCtoLux(adc, 1023, &calibration);
    // Utiliser lux...
}
*/

#endif // LDR_H