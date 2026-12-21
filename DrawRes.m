clear;
%draw figure1
Fx = load('x_FWD_model.dat');
Fy = load('y_FWD_model.dat');
Fc = load('color_FWD_model.dat');
Fx1 = Fx';
Fy1 = Fy';
Fc1 = Fc';
figure,f1=patch(Fx1,Fy1,Fc1,'LineWidth',1.0,'EdgeColor','r');
axis equal;
axis tight;
xlabel('x in m','FontName','Times New Roman','FontSize',30);
ylabel('Depth in m','FontName','Times New Roman','FontSize',30);
set(gca,'FontName','Times New Roman','FontSize',30);
hold on
Ix = load('x_INV_model.dat');
Iy = load('y_INV_model.dat');
Ic = load('color_INV_res.dat');
Ix1 = Ix';
Iy1 = Iy';
Ic1 = log10(Ic');
patch(Ix1,Iy1,Ic1,'LineWidth',1.0,'EdgeColor','k','facealpha',0);
%draw figure2
figure,f2=patch(Ix1,Iy1,Ic1,'LineWidth',1.0,'EdgeColor','w');
axis equal;
axis tight;
xlabel('x in m','FontName','Times New Roman','FontSize',30);
ylabel('Depth in m','FontName','Times New Roman','FontSize',30);
set(gca,'FontName','Times New Roman','FontSize',30);
set(gca,'CLim',[0.5,3.5]);
colormap(flipud(jet));
%show colorbar or not?
h=colorbar('YLim',[0.5 3.5],'location','EastOutside','layer','bottom','FontName','Times New Roman','FontSize',30);
title(h,strcat('lg','(\rho)'));
